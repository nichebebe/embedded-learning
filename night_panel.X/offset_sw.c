#include <xc.h>
#include <stdint.h>
#include "offset_sw.h"
#include "systick.h"
#include "rs485.h"

#define OFFSET_DEBOUNCE_MS      20UL
#define OFFSET_LONG_PRESS_MS    3000UL

static uint8_t sw_raw = 1;
static uint8_t sw_prev_raw = 1;
static uint8_t sw_stable = 1;

static uint32_t sw_debounce_start_ms = 0;
static uint32_t sw_press_start_ms = 0;

static uint8_t sw_long_press_done = 0;

offset_sw_event_t Offset_SW_Task(void){
    uint32_t now = GetTick_ms();
    
    sw_raw = PORTBbits.RB2;
    
    //Change in input state
    if(sw_raw != sw_prev_raw){
        sw_prev_raw = sw_raw;
        sw_debounce_start_ms = now;
    }
    
    // Chatter removal
    if((now - sw_debounce_start_ms) >= OFFSET_DEBOUNCE_MS){
        if(sw_stable != sw_raw){
            sw_stable = sw_raw;
            
            if(sw_stable == 0){
                
                //Confirm by pressing
                sw_press_start_ms = now;
                sw_long_press_done = 0;
                
            }else{
                
                //Confirm by released
                if(sw_long_press_done == 0){
                    return OFFSET_SW_SHORT;
                }
            }
        }
    }
    
    //Long-press detection
    if((sw_stable == 0) && (sw_raw == 0) && (sw_long_press_done == 0)){
        
        if((now - sw_press_start_ms) >= OFFSET_LONG_PRESS_MS){
            
            sw_long_press_done = 1;
            
            return OFFSET_SW_LONG;
        }
    }
    
    return OFFSET_SW_NONE;
    
}