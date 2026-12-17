/* 
 * File:   pwm.c
 * Author: os_r_
 *
 * Created on 2026/10/01, 8:00
 */

#include <xc.h>
#include <stdint.h>
#include "pwm.h"
#include "offset.h"

#define PWM_CHANNEL_COUNT 4
#define PWM_OFFSET_START_CH 4

static uint16_t adc_old[PWM_CHANNEL_COUNT];
static uint16_t duty;

void PWM_Init(void) {
    ANSELFbits.ANSELF0 = 0; //digital mode(PWM1)
    ANSELFbits.ANSELF1 = 0; //digital mode(PWM2)
    ANSELDbits.ANSELD0 = 0; //digital mode(PWM3)
    ANSELDbits.ANSELD1 = 0; //digital mode(PWM3)
    TRISFbits.TRISF0 = 0; //Output mode(PWM1)
    TRISFbits.TRISF1 = 0; //Output mode(PWM2)
    TRISDbits.TRISD0 = 0; //Ouoput mode(PWM3)
    TRISDbits.TRISD1 = 0; //OUTput mode(PWM4)


    RF0PPS = 0x18; //RF0 => PWM1S1P1
    RF1PPS = 0x19; //RF1 => PWM1S1P2
    RD0PPS = 0x1A; //RD0 => PWM2S1P1
    RD1PPS = 0x1B; //RD1 => PWM2S1P2

    /***** PWM1, 2 setting start*********************************************************/
    PWM1CONbits.EN = 0; //PWM module is not enabled

    PWM1CLKbits.CLK = 0b00010; //PWM clock source is FOSC

    //prescaler = 19 & PR1 = 1000 => 1kHz, prescaler = 0 & PR1 = 19999 => 1kHz
    PWM1CPRE = 0; //1 : 1 prescaler
    PWM1PR = 19999; //PR1 setting 1kHz

    PWM1S1CFGbits.MODE = 0b000; // Left Aligned
    PWM1S1CFGbits.POL1 = 0; //Active High PWM1
    PWM1S1CFGbits.POL2 = 0; //Active High PWM2
    PWM1S1CFGbits.PPEN = 0; //Push-Pull off

    PWM1S1P1 = 0; //PWM1 initial duty
    PWM1S1P2 = 0; //PWM2 initial duty

    PWM1CONbits.LD = 1; //Reload PR/P1/P2
    PWM1CONbits.EN = 1; //PWM1 enabled
    /***** PWM1,2 settting end*********************************************************/

    /***** PWM3, 4 setting start *********************************************************/
    PWM2CONbits.EN = 0; //PWM module is not enabled

    PWM2CLKbits.CLK = 0b00010; //PWM clock source is FOSC

    //prescaler = 19 & PR2 = 1000 => 1kHz, prescaler = 0 & PR2 = 19999 => 1kHz
    PWM2CPRE = 0; //1 : 1 prescaler
    PWM2PR = 19999; //PR2 setting 1kHz

    PWM2S1CFGbits.MODE = 0b000; // Left Aligned
    PWM2S1CFGbits.POL1 = 0; //Active High PWM3
    PWM2S1CFGbits.POL2 = 0; //Active High PWM4
    PWM2S1CFGbits.PPEN = 0; //Push-Pull off

    PWM2S1P1 = 0; //PWM3 Initial duty
    PWM2S1P2 = 0; //PWM4 Initial duty

    PWM2CONbits.LD = 1; //Reload PR/P1/P2
    PWM2CONbits.EN = 1; //PWM2 enabled
    /*****PWM2 setting end*********************************************************/
}

void PWM_Apply(uint8_t ch, uint16_t adc) {

    uint16_t scaled_adc;
    
    if (ch >= PWM_CHANNEL_COUNT) {
        return;
    }

    scaled_adc = Offset_Rescale(ch + PWM_OFFSET_START_CH, adc) >> 4;
    
//    if ((scaled_adc > adc_old[ch] + 2) || (scaled_adc + 2 < adc_old[ch])) {
    if (scaled_adc != adc_old[ch]) {
        adc_old[ch] = scaled_adc;

        duty = (uint16_t) (((uint32_t) scaled_adc * 20000UL) / 255UL);

        switch (ch) {
            case 0:
                PWM1S1P1 = duty;
                PWM1CONbits.LD = 1;
                break;

            case 1:
                PWM1S1P2 = duty;
                PWM1CONbits.LD = 1;
                break;

            case 2:
                PWM2S1P1 = duty;
                PWM2CONbits.LD = 1;
                break;

            case 3:
                PWM2S1P2 = duty;
                PWM2CONbits.LD = 1;
                break;

            default:
                break;
        }
    }
}