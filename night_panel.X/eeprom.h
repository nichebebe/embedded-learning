/* 
 * File:   eeprom.h
 * Author: os_r_
 *
 * Created on 2026/10/22, 8:54
 */

#ifndef EEPROM_H
#define	EEPROM_H

#include <stdint.h>

uint8_t EEPROM_ReadByte(uint16_t address, uint8_t *dest);
uint8_t EEPROM_Read16(uint16_t address, uint16_t *dest);
void EEPROM_Task(void);
uint8_t EEPROM_EnqueueWrite(uint16_t address, uint8_t data);
uint8_t EEPROM_GetFreeSpace(void);
uint8_t EEPROM_EnqueueWrite16(uint16_t address, uint16_t data);
uint8_t EEPROM_HasError(void);

#endif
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
//
//#endif	/* EEPROM_H */

