/*
 * pmw3360.h
 * Minimal SPI driver for the PixArt PMW3360DM-T2QU optical sensor.
 * Expects SPI configured in Mode 3 (CPOL=High, CPHA=2Edge), MSB first, <= 2 MHz.
 */

#ifndef INC_PMW3360_H_
#define INC_PMW3360_H_

#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx_hal.h"

typedef struct {
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef      *ncs_port;
    uint16_t           ncs_pin;
} PMW3360_t;

typedef struct {
    int16_t dx;
    int16_t dy;
    uint8_t squal;
    bool    moved;
} PMW3360_Motion_t;

bool PMW3360_Init(PMW3360_t *dev, uint16_t cpi);
void PMW3360_SetCPI(PMW3360_t *dev, uint16_t cpi);
void PMW3360_ReadMotion(PMW3360_t *dev, PMW3360_Motion_t *out);

#endif /* INC_PMW3360_H_ */
