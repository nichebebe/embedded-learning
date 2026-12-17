/*
 * File:   pic18f57q43_first_operation.c
 * Author: os_r_
 *
 * Created on September 14, 2026, 4:42 PM
 */


#include <xc.h>
#include <stdint.h>
#include "pwm.h"
#include "zc_h11aa1.h"
#include "offset.h"
#include "gamma.h"
#include "eeprom.h"
#include "rs485.h"
#include "systick.h"
#include "offset_sw.h"

// CONFIG1
#pragma config FEXTOSC = HS     // External Oscillator Selection (HS (crystal oscillator) above 8 MHz)
#pragma config RSTOSC = EXTOSC  // Reset Oscillator Selection (EXTOSC operating per FEXTOSC bits (device manufacturing default))

// CONFIG2
#pragma config CLKOUTEN = OFF   // Clock out Enable bit (CLKOUT function is disabled)
#pragma config PR1WAY = ON      // PRLOCKED One-Way Set Enable bit (PRLOCKED bit can be cleared and set only once)
#pragma config CSWEN = ON       // Clock Switch Enable bit (Writing to NOSC and NDIV is allowed)
#pragma config FCMEN = ON       // Fail-Safe Clock Monitor Enable bit (Fail-Safe Clock Monitor enabled)

// CONFIG3
#pragma config MCLRE = EXTMCLR  // MCLR Enable bit (If LVP = 0, MCLR pin is MCLR; If LVP = 1, RE3 pin function is MCLR )
#pragma config PWRTS = PWRT_OFF // Power-up timer selection bits (PWRT is disabled)
#pragma config MVECEN = ON      // Multi-vector enable bit (Multi-vector enabled, Vector table used for interrupts)
#pragma config IVT1WAY = ON     // IVTLOCK bit One-way set enable bit (IVTLOCKED bit can be cleared and set only once)
#pragma config LPBOREN = OFF    // Low Power BOR Enable bit (Low-Power BOR disabled)
#pragma config BOREN = SBORDIS  // Brown-out Reset Enable bits (Brown-out Reset enabled , SBOREN bit is ignored)

// CONFIG4
#pragma config BORV = VBOR_1P9  // Brown-out Reset Voltage Selection bits (Brown-out Reset Voltage (VBOR) set to 1.9V)
#pragma config ZCD = OFF        // ZCD Disable bit (ZCD module is disabled. ZCD can be enabled by setting the ZCDSEN bit of ZCDCON)
#pragma config PPS1WAY = ON     // PPSLOCK bit One-Way Set Enable bit (PPSLOCKED bit can be cleared and set only once; PPS registers remain locked after one clear/set cycle)
#pragma config STVREN = ON      // Stack Full/Underflow Reset Enable bit (Stack full/underflow will cause Reset)
#pragma config LVP = ON         // Low Voltage Programming Enable bit (Low voltage programming enabled. MCLR/VPP pin function is MCLR. MCLRE configuration bit is ignored)
#pragma config XINST = OFF      // Extended Instruction Set Enable bit (Extended Instruction Set and Indexed Addressing Mode disabled)

// CONFIG5
#pragma config WDTCPS = WDTCPS_31// WDT Period selection bits (Divider ratio 1:65536; software control of WDTPS)
#pragma config WDTE = OFF       // WDT operating mode (WDT Disabled; SWDTEN is ignored)

// CONFIG6
#pragma config WDTCWS = WDTCWS_7// WDT Window Select bits (window always open (100%); software control; keyed access not required)
#pragma config WDTCCS = SC      // WDT input clock selector (Software Control)

// CONFIG7
#pragma config BBSIZE = BBSIZE_512// Boot Block Size selection bits (Boot Block size is 512 words)
#pragma config BBEN = OFF       // Boot Block enable bit (Boot block disabled)
#pragma config SAFEN = OFF      // Storage Area Flash enable bit (SAF disabled)
#pragma config DEBUG = OFF      // Background Debugger (Background Debugger disabled)

// CONFIG8
#pragma config WRTB = OFF       // Boot Block Write Protection bit (Boot Block not Write protected)
#pragma config WRTC = OFF       // Configuration Register Write Protection bit (Configuration registers not Write protected)
#pragma config WRTD = OFF       // Data EEPROM Write Protection bit (Data EEPROM not Write protected)
#pragma config WRTSAF = OFF     // SAF Write protection bit (SAF not Write Protected)
#pragma config WRTAPP = OFF     // Application Block write protection bit (Application Block not write protected)

// CONFIG10
#pragma config CP = OFF         // PFM and Data EEPROM Code Protection bit (PFM and Data EEPROM code protection disabled)
// #pragma config statements should precede project file includes.
// Use project enums instead of #define for ON and OFF.

#define AIN_CH_1 0x00
#define AIN_CH_2 0x01
#define AIN_CH_3 0x02
#define AIN_CH_4 0x03
#define AIN_CH_5 0x04

#define OFFSET_LOW_LIMIT 1638   // 40%
#define OFFSET_HIGH_LIMIT 2457  // 60%

#define PHASE_CH_COUNT  4
#define PWM_CH_COUNT    4
#define DIMMING_CH_COUNT    8

uint16_t dimming_adc[DIMMING_CH_COUNT];

#define _XTAL_FREQ 20000000

volatile uint16_t adc_value;
volatile uint16_t phase_adc[4];
uint16_t duty;
static uint8_t offset_init_pending = 0;

static offset_remote_event_t offset_pending_state = OFFSET_NONE;
static uint16_t offset_pending_adc[OFFSET_CH_COUNT];

// OFFSET operation counters
static volatile uint16_t offset_set_execute_count = 0;
static volatile uint16_t offset_reset_execute_count = 0;
static volatile uint16_t offset_discard_count = 0;

//EEPROM test variables
static uint8_t test_write_stage = 0;
static uint32_t test_start_ms = 0;

volatile uint8_t eeprom_read_error_count = 0;
volatile uint16_t enqueue_success_count = 0;
volatile uint16_t enqueue_failed_count = 0;

volatile uint8_t debug_free_space[4];
volatile uint8_t debug_enqueue_result;
volatile uint8_t debug_address_result[4];

//OFFSET test variables
static uint16_t test_adc[8] = {
    2000, 2000, 2000, 2000,
    2000, 2000, 2000, 2000
};

volatile uint8_t debug_offset_result;
volatile uint8_t debug_load_result;

volatile uint8_t debug_read_result = 0;
volatile uint8_t debug_read_data = 0;

volatile uint8_t debug_read16_result = 0;
volatile uint16_t debug_read16_data = 0;
volatile uint8_t debug_read_address_result[5];
volatile uint8_t debug_null_result[2];
volatile uint8_t debug_busy_result = 0;
//static volatile uint8_t debug_hold_eeprom = 0;
//static volatile uint8_t debug_fill_queue = 0;

void PIN_Init(void) {
    ANSELBbits.ANSELB1 = 0;
    TRISBbits.TRISB1 = 1;

    //Offset sw setting
    ANSELBbits.ANSELB2 = 0; //digital
    TRISBbits.TRISB2 = 1; //input
    WPUBbits.WPUB2 = 1; //weak pull-up enable
    TRISBbits.TRISB3 = 0;
    LATBbits.LATB3 = 0;

}

void ADC_Init(void) {
    // RA0 = AIN1 PWM01
    ANSELAbits.ANSELA0 = 1;
    TRISAbits.TRISA0 = 1;
    /*ADC input channel = RA0 / ANA0 datasheet:p.749
      ADPCH = 0x00;*/

    // RA1 = AIN2 Phase01
    ANSELAbits.ANSELA1 = 1;
    TRISAbits.TRISA1 = 1;

    // RA2 = AIN3 Phase02
    ANSELAbits.ANSELA2 = 1;
    TRISAbits.TRISA2 = 1;

    // RA3 = AIN3 Phase03
    ANSELAbits.ANSELA3 = 1;
    TRISAbits.TRISA3 = 1;

    // RA4 = AIN4 Phase04
    ANSELAbits.ANSELA4 = 1;
    TRISAbits.TRISA4 = 1;

    // RA5 test
    ANSELAbits.ANSELA5 = 0;
    TRISAbits.TRISA5 = 0;

    //Basic ADC mode datasheet:p.744
    ADCON2bits.MD = 0b000;

    // ADC clock source
    ADCON0bits.CS = 1;

    //Right justified
    ADCON0bits.FM = 1;

    //Continuous conversion off
    ADCON0bits.CONT = 0;

    //ADC enable
    ADCON0bits.ON = 1;
}

uint16_t ADC_Read(uint8_t channel) {
    ADPCH = channel; //ADC channel select

    ADCON0bits.GO = 1; //Start ADC
    while (ADCON0bits.GO); //wait GO=0

    return ADRES;
}

uint16_t ADC_Read_Average(uint8_t channel) {
    uint32_t total = 0;

    ADC_Read(channel);

    for (uint8_t i = 0; i < 8; i++) {
        total += ADC_Read(channel);
    }

    return (uint16_t) (total / 8);
}

static void Offset_CapturePendingCommand(void) {
    if (offset_pending_state == OFFSET_NONE) {
        offset_pending_state = RS485_GetPendingCommand();

        if (offset_pending_state == OFFSET_SET) {
            for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {
                offset_pending_adc[ch] = RS485_GetPendingADC(ch);
            }
        }
    }
}

static void Offset_ExecutePendingCommand(void) {

    if (EEPROM_HasError()) {
        if ((offset_pending_state != OFFSET_NONE) && (offset_discard_count < 0xFFFF)) {
            offset_discard_count++;
        }
        offset_pending_state = OFFSET_NONE;
        return;
    }

    switch (offset_pending_state) {
        case OFFSET_SET:

            if (Offset_ApplyAll(offset_pending_adc, OFFSET_CH_COUNT)) {
                offset_pending_state = OFFSET_NONE;
                if (offset_set_execute_count < 0xFFFF) {
                    offset_set_execute_count++;
                }
            }


            break;

        case OFFSET_RESET:
            if (Offset_ResetAll()) {
                offset_pending_state = OFFSET_NONE;
                if (offset_reset_execute_count < 0xFFFF) {
                    offset_reset_execute_count++;
                }
            }
            break;

        case OFFSET_NONE:
        default:
            break;
    }
}

static void Offset_CaptureLocalCommand(void) {
    switch (Offset_SW_Task()) {
        case OFFSET_SW_SHORT:
            if ((offset_pending_state == OFFSET_NONE) && (!offset_init_pending)
                    && RS485_IsDataValid()) {
                offset_pending_state = OFFSET_SET;
                for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {
                    offset_pending_adc[ch] = dimming_adc[ch];
                }
            }
            else if(offset_discard_count < 0xFFFF){
                offset_discard_count++;
            }

            break;

        case OFFSET_SW_LONG:
            if ((offset_pending_state == OFFSET_NONE) && (!offset_init_pending)){
                offset_pending_state = OFFSET_RESET;
            }
            else if(offset_discard_count < 0xFFFF){
                offset_discard_count++;
            }
            
            break;

        case OFFSET_SW_NONE:
        default:
            break;
    }
}

void main(void) {

    uint8_t magic_value;

    PIN_Init();
    ADC_Init();
    PWM_Init();
    Zc_Init();
    Phase_Timer0_Init();
    RS485_Init();
    Timer2_Init();

    /*********Offset Initialization Retry Test - Readback******/

    //    for(uint8_t i = 0; i < 40; i++){
    //        if(EEPROM_ReadByte(200 + i) != i){
    //            eeprom_read_error_count++;
    //        }
    //    }
    //    
    //    for(uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++){
    //        if(EEPROM_Read16(ch * 2) != 0){
    //            eeprom_read_error_count++;
    //        }
    //        if(EEPROM_Read16(16 + ch * 2) != 0x0FFF){
    //            eeprom_read_error_count++;
    //        }
    //    }
    //    
    //    if(EEPROM_ReadByte(EEPROM_MAGIC_ADDR) != EEPROM_MAGIC_VALUE){
    //        eeprom_read_error_count++;
    //    }

    /********* Auto Recovery Test - Readback ************/

    //    if(EEPROM_Read16(30) != 0xFFFF){
    //        eeprom_read_error_count++;
    //    }
    //    
    //    if(EEPROM_ReadByte(EEPROM_MAGIC_ADDR) != EEPROM_MAGIC_VALUE){
    //        eeprom_read_error_count++;
    //    }
    //    
    /******************* end ************************/

    /********* Offset Initializaton Retry Test - Setup ***********/
    //    for(uint8_t i = 0; i < 40; i++){
    //        if(EEPROM_EnqueueWrite(200 + i, i)){
    //            enqueue_success_count++;
    //        }
    //        else{
    //            enqueue_failed_count++;
    //        }
    //    }
    //    
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    //    
    //    debug_offset_result = Offset_ResetAll();
    //    
    //    if(!debug_offset_result){
    //        offset_init_pending = 1;
    //    }
    /******************* end ************************/

    /****** EEPROM_ReadByte Test **************/
    //    
    //    uint8_t test_read_data = 0;
    //    
    //    debug_read_result = EEPROM_ReadByte(200, &test_read_data);
    //    debug_read_data = test_read_data;
    //    
    /******************* end ************************/

    /********* EEPROM Read16 Test **********/

    //    uint16_t test_read16_data = 0;
    //    
    //    debug_read16_result = EEPROM_Read16(1022, &test_read16_data);
    //    debug_read16_data = test_read16_data;
    /******************* end ************************/

    /********** EEPROM Read Address Boundary Test *******/
    //    test_read_data = 0xAA;
    //    test_read16_data = 0xABCD;
    //    
    //    debug_read_address_result[0] = EEPROM_ReadByte(1024, &test_read_data);
    //    debug_read_address_result[1] = EEPROM_ReadByte(65535, &test_read_data);
    //    debug_read_address_result[2] = EEPROM_Read16(1023, &test_read16_data);
    //    debug_read_address_result[3] = EEPROM_Read16(65535, &test_read16_data);
    ////    debug_read_address_result[4] = EEPROM_ReadByte(1022, &test_read_data);
    //    
    //    debug_read_data = test_read_data;
    //    debug_read16_data = test_read16_data;

    /******************* end ************************/

    /******** EEPROM NULL Pointer Test **********/

    //    debug_null_result[0] = EEPROM_ReadByte(200, NULL);
    //    debug_null_result[1] = EEPROM_Read16(1022, NULL);
    /******************* end ************************/

    /********** EEPROM BUSY Read Test **********/

    //    test_read_data = 0xAA;
    //    debug_busy_result = EEPROM_ReadByte(200, &test_read_data);
    //    debug_read_data = test_read_data;

    /******************* end ************************/

    if (!EEPROM_ReadByte(EEPROM_MAGIC_ADDR, &magic_value)) {

    } else if (magic_value != EEPROM_MAGIC_VALID) {
        if (!Offset_ResetAll()) {
            offset_init_pending = 1;
        }
    } else {
        if (!Offset_LoadAll()) {
            if (!EEPROM_HasError()) {
                if (!Offset_ResetAll()) {
                    offset_init_pending = 1;
                }
            }
        }
    }

    /******* Offset_Reset Boundary Test **********/

    //    uint16_t test_apply_adc[8] = {
    //        200, 3100, 400, 3300,
    //        600, 3500, 800, 3700
    //    };
    //    for(uint8_t i = 0; i < 45; i++){
    //        EEPROM_EnqueueWrite(200 + i, i);
    //    }

    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    //    debug_offset_result = Offset_ApplyAll(test_apply_adc, OFFSET_CH_COUNT);
    //    debug_free_space[1] = EEPROM_GetFreeSpace();

    /******************* end ************************/

    /******** Offset Apply Write Order Test ********/

    //    uint16_t test_apply_adc[8] ={
    //        100, 3000, 300, 3200,
    //        500, 3400, 700, 3600
    //    };
    //    
    //    debug_offset_result = Offset_ApplyAll(test_apply_adc, OFFSET_CH_COUNT);

    /******************* end ************************/

    /******** Offset Reset Write Order Test ********/

    //    debug_offset_result = Offset_ResetAll();

    /******************* end ************************/

    /******** Offset Restore Test - Setup ********/

    //    EEPROM_EnqueueWrite16(0, 500);
    //    EEPROM_EnqueueWrite16(16, 3500);
    /******************* end ************************/

    /********* Invalid Offset Test - Setup *********/
    //    EEPROM_EnqueueWrite16(30, 0xFFFF);
    /******************* end ************************/

    //    /******** Queue Full Test **************/
    //    for(uint8_t i = 0; i < 65; i++){
    //        if(EEPROM_EnqueueWrite(200 + i, i)){
    //            enqueue_success_count++;
    //        }
    //        else{
    //            enqueue_failed_count++;
    //        }
    //    }
    /******************* end ************************/

    /********** Queue Wraparound Test - Setup ********/
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    //    
    //    for(uint8_t i = 0; i < 40; i++){
    //        EEPROM_EnqueueWrite(100 + i, i);
    //    }
    //    
    //    debug_free_space[1] = EEPROM_GetFreeSpace();
    //    
    //    test_start_ms = GetTick_ms();
    /******************* end ************************/

    /********** Free Space Test *************/
    //    for(uint8_t i = 10; i < 63; i++){
    //        EEPROM_EnqueueWrite(200 + i, i);
    //    }
    //    
    //    debug_free_space[2] = EEPROM_GetFreeSpace();

    /******************* end ************************/

    /**********16-bit Enqueue Rejection Test **********/
    //    for (uint8_t i = 0; i < 62; i++){
    //        EEPROM_EnqueueWrite(200 + i, i);
    //    }
    //    
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    //    debug_enqueue_result = EEPROM_EnqueueWrite16(100, 0x0DEF);
    //    debug_free_space[1] = EEPROM_GetFreeSpace();
    /******************* end ************************/


    /*************Offset Unit Test********************/
    //    debug_offset_result = Offset_ApplyAll(test_adc, DIMMING_CH_COUNT);
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    /******************* end ************************/

    /**********EEPROM Readback Test*************/
    //        for(uint8_t i = 0; i < 80; i++){
    //            if(EEPROM_ReadByte(100 + i) != i){
    //                eeprom_read_error_count++;
    //            }
    //        }
    /******************* end ************************/

    /************ Offset Load Error Test - Setup ********/
    //    for(uint8_t ch= 0; ch < OFFSET_CH_COUNT; ch++){
    //        
    //        EEPROM_EnqueueWrite16(ch * 2, (ch + 1) * 100);
    //        
    //        if(ch == 7){
    //            EEPROM_EnqueueWrite16(16 + (ch * 2), 0xFFFF);
    //        }
    //        else{
    //            EEPROM_EnqueueWrite16(16 + (ch * 2), 3000 + (ch * 100));
    //        }
    //    }
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    /******************* end ************************/

    /************* Offset Load Error Test - Readback ********/
    //    for(uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++){
    //        uint16_t expected_lower = (ch + 1) * 100;
    ////        uint16_t expected_upper = (ch == 7) ? 0xFFFF : (3000 + ch * 100);
    //        uint16_t expected_upper = 3000 + ch *100;
    //        
    //        if(EEPROM_Read16(ch * 2) != expected_lower){
    //            eeprom_read_error_count++;
    //        }
    //        
    //        if(EEPROM_Read16(16 + ch * 2) != expected_upper){
    //            eeprom_read_error_count++;
    //        }
    //    }
    //    
    //    debug_load_result = Offset_LoadAll();

    /******************* end ************************/

    /************Offset Load Normal Test - Setup ************/

    //    debug_enqueue_result = EEPROM_EnqueueWrite16(30, 3700);

    /******************* end ************************/

    /********* Auto Recovery Test - Setup *************/

    //    debug_enqueue_result = EEPROM_EnqueueWrite16(30, 0xFFFF);
    //    
    //    EEPROM_EnqueueWrite(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VALUE);

    /******************* end ************************/

    /******* EEPROM Write Error Test - Stepup ********/

    //    debug_enqueue_result = EEPROM_EnqueueWrite(200, 0x55);

    /******************* end ************************/

    /******* EEPROM Address Boundary Test - 8bit ********/
    //    debug_address_result[0] = EEPROM_EnqueueWrite(1022, 0x55);
    //    debug_address_result[1] = EEPROM_EnqueueWrite(1023, 0xAA);
    //    debug_address_result[2] = EEPROM_EnqueueWrite(1024, 0x12);
    //    debug_address_result[3] = EEPROM_EnqueueWrite(65535, 0x34);
    //    debug_address_result[0] = EEPROM_EnqueueWrite16(1022, 0x1234);
    //    debug_address_result[1] = EEPROM_EnqueueWrite16(1023, 0x5678);
    //    debug_address_result[2] = EEPROM_EnqueueWrite16(1024, 0x9ABC);
    //    debug_address_result[3] = EEPROM_EnqueueWrite16(65535, 0xDEF0);
    //    
    //    debug_free_space[0] = EEPROM_GetFreeSpace();
    /******************* end ************************/

    while (1) {

        RS485_Task();

        /******* Pending Command Test **********/
//                if(debug_fill_queue){
//                    debug_hold_eeprom = 1;
//                    
//                    for (uint8_t i = 0; i < 62; i++){
//                        EEPROM_EnqueueWrite(200 + i, i);
//                    }
//                    
//                    debug_fill_queue = 0;
//                }
        /******************* end ************************/
//                if(!debug_hold_eeprom){
//                    EEPROM_Task();
//                }

        EEPROM_Task();

        //Offset initializing retry
        if (offset_init_pending) {
            if (EEPROM_HasError() || Offset_ResetAll()) {

                offset_init_pending = 0;
            }
        }

        //Get remote ADC values
        for (uint8_t i = 0; i < DIMMING_CH_COUNT; i++) {
            dimming_adc[i] = RS485_GetADC(i);
        }
        
        if (!offset_init_pending) {
            Offset_CapturePendingCommand();   
        }
        
        Offset_CaptureLocalCommand();
        
        if(!offset_init_pending){
            Offset_ExecutePendingCommand();
        }
        /****** EEPROM Error Rejection Test *****/
        //        if(EEPROM_HasError() && (test_write_stage == 0)){
        //            
        ////            lower_offset[0] = 500;
        ////            upper_offset[0] = 3500;
        //            
        //            debug_offset_result = Offset_ApplyAll(test_adc, DIMMING_CH_COUNT);
        //            
        ////            debug_offset_result = Offset_ResetAll();
        //            
        ////            debug_enqueue_result = EEPROM_EnqueueWrite16(201, 0xABCD);
        //            
        //            debug_free_space[0] = EEPROM_GetFreeSpace();
        //            
        //            test_write_stage = 1;
        //        }



        /************ Queue Wraparound Test - Task ******/
        //        if((test_write_stage == 0) && 
        //                ((GetTick_ms() - test_start_ms) >= 1000UL) && 
        //                (EEPROM_GetFreeSpace() == 63)){
        //            debug_free_space[2] = EEPROM_GetFreeSpace();
        //            
        //            for(uint8_t i = 40; i < 80; i++){
        //                EEPROM_EnqueueWrite(100 + i, i);
        //            }
        //            
        //            debug_free_space[3] = EEPROM_GetFreeSpace();
        //            
        //            test_write_stage = 1;
        //        }
        /******************* end ************************/

        /*********** RS485 Stress Test ************/
        //        if((GetTick_ms() - test_start_ms) >= 1000UL){
        //            
        //            test_start_ms = GetTick_ms();
        //            
        //            for(uint8_t i = 0; i < 50; i++){
        //                if(EEPROM_EnqueueWrite(200 + i, i)){
        //                    enqueue_success_count++;
        //                }else{
        //                    enqueue_failed_count++;
        //                }
        //            }
        //        }
        //      /******************* end ************************/


        

        // Phase 4ch
        for (uint8_t i = 0; i < PHASE_CH_COUNT; i++) {
            Phase_SetADC(i, dimming_adc[i]);
        }

        // PWM 4ch
        for(uint8_t i = 0; i < PWM_CH_COUNT; i++){
            PWM_Apply(i, dimming_adc[i + PHASE_CH_COUNT]);
        }
        //PWM 1ch
//        PWM_Apply(dimming_adc[4]);

        //offset sw
//        switch (Offset_SW_Task()) {
//            case OFFSET_SW_SHORT:
//                //                Offset_ApplyAll(dimming_adc, DIMMING_CH_COUNT);
//
//                break;
//
//            case OFFSET_SW_LONG:
//                //                Offset_ResetAll();
//
//                break;
//
//            case OFFSET_SW_NONE:
//            default:
//
//                break;
//        }

        Phase_PrepareNextEvents();
    }
}