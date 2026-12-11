/*
 * File:   eeprom.c
 * Author: os_r_
 *
 * Created on 2026/10/22, 8:51
 */


#include <xc.h>
#include <stdint.h>
#include "eeprom.h"
#include "systick.h"

#define DFM_BASE_ADDRESS 0x380000UL
#define EEPROM_WRITE_QUEUE_SIZE 64
#define EEPROM_MAX_RETRY_COUNT 3
#define EEPROM_WRITE_TIMEOUT_MS 20UL
#define EEPROM_SIZE 1024UL
#define EEPROM_READ_TIMEOUT_MS 1UL

volatile uint8_t debug_wrerr = 0;
volatile uint24_t debug_nvmadr;
volatile uint8_t debug_nvmdat;

typedef enum {
    EEPROM_IDLE = 0,
    EEPROM_WRITING = 1,
    EEPROM_ERROR = 2
} eeprom_state_t;

static eeprom_state_t eeprom_state = EEPROM_IDLE;

typedef struct {
    uint16_t address;
    uint8_t data;
} eeprom_write_request_t;

static eeprom_write_request_t write_queue[EEPROM_WRITE_QUEUE_SIZE];
static uint8_t write_head = 0;
static uint8_t write_tail = 0;

volatile uint16_t eeprom_write_error_count = 0;
static uint8_t eeprom_retry_count = 0;

volatile uint8_t debug_force_write_error = 0;
volatile uint8_t debug_force_busy = 0;

static uint32_t eeprom_write_start_ms = 0;
volatile uint16_t eeprom_timeout_count = 0;
volatile uint16_t eeprom_read_timeout_count = 0;

static uint8_t EEPROM_IsBusy(void) {
    return (debug_force_busy || NVMCON0bits.GO) ? 1 : 0 ;
}

static uint8_t EEPROM_StartWrite(uint16_t address, uint8_t data) {
    uint8_t gie_state;

    if ((!EEPROM_IsBusy()) && (eeprom_state == EEPROM_IDLE)) {
        gie_state = INTCON0bits.GIE;

        NVMCON1bits.WRERR = 0;

        NVMADR = DFM_BASE_ADDRESS + address;
        NVMDATL = data;
        NVMCON1bits.CMD = 0x03;
        INTCON0bits.GIE = 0;

        NVMLOCK = 0x55;
        NVMLOCK = 0xAA;
        NVMCON0bits.GO = 1;
        
        INTCON0bits.GIE = gie_state;
        
        eeprom_write_start_ms = GetTick_ms();

        eeprom_state = EEPROM_WRITING;

        return 1;
    }

    return 0;
}

uint8_t EEPROM_EnqueueWrite(uint16_t address, uint8_t data) {
    
    uint8_t next_head = write_head + 1;

    if((eeprom_state == EEPROM_ERROR) || (address >= EEPROM_SIZE)){
        return 0;
    }
    
    if (next_head >= EEPROM_WRITE_QUEUE_SIZE) {
        next_head = 0;
    }

    if (next_head != write_tail) {
        write_queue[write_head].address = address;
        write_queue[write_head].data = data;
        write_head = next_head;

        return 1;
    }

    return 0;
}

void EEPROM_Task(void) {
    if ((eeprom_state == EEPROM_IDLE) && (write_head != write_tail)) {
        uint16_t address = write_queue[write_tail].address;
        uint8_t data = write_queue[write_tail].data;

        EEPROM_StartWrite(address, data);
        //        if(EEPROM_StartWrite(address, data)){
        //            write_tail++;
        //            if(write_tail >= EEPROM_WRITE_QUEUE_SIZE){
        //                write_tail = 0;
        //            }
        //        }
    }

    if ((!EEPROM_IsBusy()) && (eeprom_state == EEPROM_WRITING)) {

        debug_wrerr = (debug_force_write_error) ? 1 : NVMCON1bits.WRERR;

        if (debug_wrerr && (eeprom_write_error_count < 0xFFFF)) {
            eeprom_write_error_count++;
        }

        if (!debug_wrerr) {
            write_tail++;
            if (write_tail >= EEPROM_WRITE_QUEUE_SIZE) {
                write_tail = 0;
            }

            eeprom_retry_count = 0;
            eeprom_state = EEPROM_IDLE;
            
        } else {
            if (eeprom_retry_count < EEPROM_MAX_RETRY_COUNT) {
                eeprom_retry_count++;
                eeprom_state = EEPROM_IDLE;
            }
            else{
                eeprom_state = EEPROM_ERROR;
            }
        }


        NVMCON1bits.CMD = 0x00;
//        eeprom_state = EEPROM_IDLE;
    }
    
    if(EEPROM_IsBusy() && (eeprom_state == EEPROM_WRITING) && 
            ((GetTick_ms() - eeprom_write_start_ms) >= EEPROM_WRITE_TIMEOUT_MS)){
        
        eeprom_state = EEPROM_ERROR;
        
        if(eeprom_timeout_count < 0xFFFF){
            eeprom_timeout_count++;
        }
    }
}


uint8_t EEPROM_EnqueueWrite16(uint16_t address, uint16_t data) {
    uint8_t high_byte;
    uint8_t low_byte;

    if ((eeprom_state != EEPROM_ERROR) && (EEPROM_GetFreeSpace() >= 2) &&
            (address < EEPROM_SIZE - 1)) {

        high_byte = (uint8_t) (data >> 8);
        low_byte = (uint8_t) (data & 0xFF);

        EEPROM_EnqueueWrite(address, high_byte);
        EEPROM_EnqueueWrite(address + 1, low_byte);

        return 1;
    }

    return 0;
}

uint8_t EEPROM_ReadByte(uint16_t address, uint8_t *dest) {
    
    uint32_t read_start_ms;

    if((address > EEPROM_SIZE - 1) || (dest == NULL) || 
            EEPROM_IsBusy() || (eeprom_state != EEPROM_IDLE) ||
            (write_head != write_tail)){
        
        return 0;
    }
    
    NVMADR = DFM_BASE_ADDRESS + address;
    NVMCON1bits.CMD = 0x00;
    NVMCON0bits.GO = 1;
    read_start_ms = GetTick_ms();
    
    while (NVMCON0bits.GO){
        if(GetTick_ms() - read_start_ms >= EEPROM_READ_TIMEOUT_MS){
            eeprom_state = EEPROM_ERROR;
            if(eeprom_read_timeout_count < 0xFFFF){
                eeprom_read_timeout_count++;
            }
            return 0;
        }
    }

    *dest = NVMDATL;
    
    return 1;
//    return NVMDATL;
}


uint8_t EEPROM_Read16(uint16_t address, uint16_t *dest) {

    uint8_t high_byte;
    uint8_t low_byte;

    if((address > EEPROM_SIZE - 2) || (dest == NULL)){
        return 0;
    }
    
    if(!EEPROM_ReadByte(address, &high_byte)){
        return 0;
    }
    
    if(!EEPROM_ReadByte(address + 1, &low_byte)){
        return 0;
    }
    
    *dest = ((uint16_t)high_byte << 8) | low_byte;

    return 1;
}

uint8_t EEPROM_GetFreeSpace(void) {
    uint8_t used;

    if (write_head >= write_tail) {
        used = write_head - write_tail;
    } else {
        used = EEPROM_WRITE_QUEUE_SIZE - write_tail + write_head;
    }

    return (EEPROM_WRITE_QUEUE_SIZE - 1) -used;
}

uint8_t EEPROM_HasError(void){
    return (eeprom_state == EEPROM_ERROR);
}
