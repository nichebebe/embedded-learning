/* 
 * File:   offset.c
 * Author: os_r_
 *
 * Created on 2026/10/21, 13:04
 */

#include <xc.h>
#include <stdint.h>
#include "offset.h"
#include "eeprom.h"
#include "zc_h11aa1.h"

#define OFFSET_LOW_LIMIT 1638
#define OFFSET_HIGH_LIMIT 2457

#define EEPROM_LOWER_BASE 0
#define EEPROM_UPPER_BASE 16

#define OFFSET_RESET_WRITE_COUNT (OFFSET_CH_COUNT * 4 + 2)


uint16_t lower_offset[OFFSET_CH_COUNT] = {
    0, 0, 0, 0,
    0, 0, 0, 0
};

uint16_t upper_offset[OFFSET_CH_COUNT] = {
    4095, 4095, 4095, 4095,
    4095, 4095, 4095, 4095
};

uint16_t Offset_Rescale(uint8_t ch, uint16_t adc) {
    uint16_t data_vol;
    uint16_t lower;
    uint16_t upper;
    uint16_t span;
    uint16_t value;

    if (ch >= OFFSET_CH_COUNT) {
        return adc;
    }

    data_vol = adc >> 4;

    lower = lower_offset[ch] >> 4;
    upper = upper_offset[ch] >> 4;

    if (data_vol <= 2) {
        return 0;
    }

    if (upper <= lower) {
        return adc;
    }

    span = upper - lower;

    value = (uint16_t) (lower + ((uint32_t) (data_vol - 3) * span) / 252UL);

    return (uint16_t) (value << 4);

    //    if (adc <= lower) {
    //        return 0;
    //    }
    //
    //    if (adc >= upper) {
    //        return 4095;
    //    }
    //
    //    return (uint16_t) (((uint32_t) (adc - lower) * 4095UL) / (upper - lower));
}

static offset_result_t Offset_JudgeFromADC(uint8_t ch, uint16_t adc) {
    if (ch >= OFFSET_CH_COUNT) {
        return OFFSET_NO_CHANGE;
    }

    if (adc <= OFFSET_LOW_LIMIT) {
        return OFFSET_LOWER_CHANGED;
    }

    if (adc >= OFFSET_HIGH_LIMIT) {
        return OFFSET_UPPER_CHANGED;
    }

    return OFFSET_NO_CHANGE;
}

offset_result_t Offset_SetFromADC(uint8_t ch, uint16_t adc) {
    if (ch >= OFFSET_CH_COUNT) {
        return OFFSET_NO_CHANGE;
    }

    if (adc <= OFFSET_LOW_LIMIT) {
        lower_offset[ch] = adc;
        return OFFSET_LOWER_CHANGED;
    } else if (adc >= OFFSET_HIGH_LIMIT) {
        upper_offset[ch] = adc;
        return OFFSET_UPPER_CHANGED;
    }

    return OFFSET_NO_CHANGE;
}

uint8_t Offset_LoadAll(void) {
    uint16_t lower_offset_snapshot[OFFSET_CH_COUNT];
    uint16_t upper_offset_snapshot[OFFSET_CH_COUNT];

    for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {

        if(!EEPROM_Read16(EEPROM_LOWER_BASE + (ch * 2), &lower_offset_snapshot[ch])){
            return 0;
        }
        if(!EEPROM_Read16(EEPROM_UPPER_BASE + (ch * 2), &upper_offset_snapshot[ch])){
            return 0;
        }

        if (lower_offset_snapshot[ch] > OFFSET_LOW_LIMIT) {
            return 0;
        }

        if ((upper_offset_snapshot[ch] < OFFSET_HIGH_LIMIT) ||
                (upper_offset_snapshot[ch] > 0x0FFF)) {
            return 0;
        }
    }

    for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {
        lower_offset[ch] = lower_offset_snapshot[ch];
        upper_offset[ch] = upper_offset_snapshot[ch];
    }

    return 1;
}

uint8_t Offset_SaveLower(uint8_t ch) {
    if (ch >= OFFSET_CH_COUNT) {
        return 0;
    }

    return EEPROM_EnqueueWrite16(EEPROM_LOWER_BASE + (ch * 2), lower_offset[ch]);
}

uint8_t Offset_SaveUpper(uint8_t ch) {
    if (ch >= OFFSET_CH_COUNT) {
        return 0;
    }

    return EEPROM_EnqueueWrite16(EEPROM_UPPER_BASE + (ch * 2), upper_offset[ch]);
}

uint8_t Offset_ResetAll(void) {
    if ((EEPROM_GetFreeSpace() < OFFSET_RESET_WRITE_COUNT) || 
            (EEPROM_HasError())) {
        
        return 0;
    }

    for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {
        lower_offset[ch] = 0;
        upper_offset[ch] = 4095;
    }

    //    Phase_Suspend();
    EEPROM_EnqueueWrite(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_INVALID);

    for (uint8_t ch = 0; ch < OFFSET_CH_COUNT; ch++) {
        Offset_SaveLower(ch);
        Offset_SaveUpper(ch);
    }
    EEPROM_EnqueueWrite(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VALID);

    //    Phase_Resume();

    return 1;
}

uint8_t Offset_ApplyAll(const volatile uint16_t *adc, uint8_t ch_count) {
    offset_result_t result[OFFSET_CH_COUNT];
    //    uint8_t offset_changed = 0;
    uint8_t changed_ch_count = 0;
    uint8_t required_write_count = 0;

    if (ch_count > OFFSET_CH_COUNT) {
        
        return 0;
    }

    for (uint8_t ch = 0; ch < ch_count; ch++) {
        //        result[ch] = Offset_SetFromADC(ch, adc[ch]);
        result[ch] = Offset_JudgeFromADC(ch, adc[ch]);

        if (result[ch] != OFFSET_NO_CHANGE) {
            //            offset_changed = 1;
            changed_ch_count++;
        }
    }

    if (changed_ch_count == 0) {
        return 1;
    }

    required_write_count = (changed_ch_count * 2) + 2;

    if ((required_write_count > EEPROM_GetFreeSpace()) || EEPROM_HasError()) {
        return 0;
    }

    //    if(offset_changed){
    //        Phase_Suspend();

    EEPROM_EnqueueWrite(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_INVALID);
    
    for (uint8_t ch = 0; ch < ch_count; ch++) {
        if (result[ch] == OFFSET_LOWER_CHANGED) {
            lower_offset[ch] = adc[ch];
            Offset_SaveLower(ch);

        } else if (result[ch] == OFFSET_UPPER_CHANGED) {
            upper_offset[ch] = adc[ch];
            Offset_SaveUpper(ch);

        }
    }

    EEPROM_EnqueueWrite(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VALID);

    return 1;
    //        Phase_Resume();
    //    }
}

