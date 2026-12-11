/* 
 * File:   offset_sw.h
 * Author: os_r_
 *
 * Created on 2026/11/28, 13:08
 */

#ifndef OFFSET_SW_H
#define	OFFSET_SW_H

#include <stdint.h>

typedef enum {
    OFFSET_SW_NONE,
    OFFSET_SW_SHORT,
    OFFSET_SW_LONG
} offset_sw_event_t;

offset_sw_event_t Offset_SW_Task(void);

#endif	/* OFFSET_SW_H */

