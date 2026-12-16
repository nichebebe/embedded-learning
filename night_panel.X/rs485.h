/* 
 * File:   rs485.h
 * Author: os_r_
 *
 * Created on 2026/11/24, 14:08
 */

#ifndef RS485_H
#define	RS485_H

#include <xc.h>
#include <stdint.h>

void RS485_Init(void);
void RS485_Task(void);
uint16_t RS485_GetADC(uint8_t ch);
//uint8_t RS485_GetPendingCommand(void);
uint16_t RS485_GetPendingADC(uint8_t ch);

typedef enum {
    OFFSET_NONE = 0x00,
    OFFSET_SET  = 0x01,
    OFFSET_RESET = 0x02
} offset_remote_event_t;

offset_remote_event_t RS485_GetPendingCommand(void);

uint8_t RS485_IsDataValid(void);


#endif	/* RS485_H */

