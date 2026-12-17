/* 
 * File:   pwm.h
 * Author: os_r_
 *
 * Created on 2026/10/01, 8:00
 */

#ifndef PWM_H
#define	PWM_H

#include <stdint.h>

void PWM_Init(void);
void PWM_Apply(uint8_t ch, uint16_t adc);

//#endif
//
//#ifdef	__cplusplus
//extern "C" {
//#endif
//
//
//
//
//#ifdef	__cplusplus
//}
//#endif

#endif	/* PWM_H */

