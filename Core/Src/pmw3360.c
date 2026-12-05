/*
 * pmw3360.c
 */

#include "pmw3360.h"
#include "pmw3360_srom.h"

/* PMW3360 Register Addresses */
#define REG_PRODUCT_ID       0x00U
#define REG_MOTION           0x02U
#define REG_DELTA_Y_H        0x06U
#define REG_CONFIG1          0x0FU
#define REG_CONFIG2          0x10U
#define REG_SROM_ENABLE      0x13U
#define REG_OBSERVATION      0x24U
#define REG_SROM_ID          0x2AU
#define REG_POWER_UP_RESET   0x3AU
#define REG_MOTION_BURST     0x50U
#define REG_SROM_LOAD_BURST  0x62U

#define PMW3360_PRODUCT_ID   0x42U
#define PMW3360_SROM_VER     0x04U
#define SPI_WRITE_BIT        0x80U
#define SPI_TIMEOUT_MS       10U

static void dwt_init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* Use Cortex-M4 DWT cycle counter for microsecond SPI delays */
static void delay_us(uint32_t us) {
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (HAL_RCC_GetHCLKFreq() / 1000000U);
    while ((DWT->CYCCNT - start) < ticks) {
    }
}

static inline void ncs_low(const PMW3360_t *dev) {
    HAL_GPIO_WritePin(dev->ncs_port, dev->ncs_pin, GPIO_PIN_RESET);
}

static inline void ncs_high(const PMW3360_t *dev) {
    HAL_GPIO_WritePin(dev->ncs_port, dev->ncs_pin, GPIO_PIN_SET);
}

static uint8_t read_reg(const PMW3360_t *dev, uint8_t addr) {
    uint8_t tx = addr & (uint8_t)(~SPI_WRITE_BIT);
    uint8_t rx = 0;

    ncs_low(dev);
    delay_us(1);
    HAL_SPI_Transmit(dev->hspi, &tx, 1, SPI_TIMEOUT_MS);
    delay_us(160); /* t_SRAD */
    HAL_SPI_Receive(dev->hspi, &rx, 1, SPI_TIMEOUT_MS);
    delay_us(1);
    ncs_high(dev);
    delay_us(20);  /* t_SRR */

    return rx;
}

static void write_reg(const PMW3360_t *dev, uint8_t addr, uint8_t data) {
    uint8_t tx[2] = { (uint8_t)(addr | SPI_WRITE_BIT), data };

    ncs_low(dev);
    delay_us(1);
    HAL_SPI_Transmit(dev->hspi, tx, 2, SPI_TIMEOUT_MS);
    delay_us(35);  /* t_SCLK-NCS (write) */
    ncs_high(dev);
    delay_us(180); /* t_SWW / t_SWR (write recovery)*/
}

/* PMW3360 stores tracking firmware in volatile RAM so must be re-uploaded on every power-on */
static void upload_srom(const PMW3360_t *dev) {
    write_reg(dev, REG_CONFIG2, 0x00U);
    write_reg(dev, REG_SROM_ENABLE, 0x1DU);
    HAL_Delay(10);
    write_reg(dev, REG_SROM_ENABLE, 0x18U);

    uint8_t burst_cmd = REG_SROM_LOAD_BURST | SPI_WRITE_BIT;
    ncs_low(dev);
    delay_us(1);
    HAL_SPI_Transmit(dev->hspi, &burst_cmd, 1, SPI_TIMEOUT_MS);
    delay_us(15);

    for (uint16_t i = 0; i < PMW3360_SROM_LENGTH; i++) {
        uint8_t byte = pmw3360_srom[i];
        HAL_SPI_Transmit(dev->hspi, &byte, 1, SPI_TIMEOUT_MS);
        delay_us(15); /* t_LOAD */
    }

    ncs_high(dev);
    delay_us(200); /* t_BEXIT */
}

void PMW3360_SetCPI(PMW3360_t *dev, uint16_t cpi) {
    if (cpi < 100U)   cpi = 100U;
    if (cpi > 12000U) cpi = 12000U;

    uint8_t reg_val = (uint8_t)((cpi / 100U) - 1U);
    write_reg(dev, REG_CONFIG1, reg_val);
    write_reg(dev, REG_MOTION_BURST, 0x00U); /* Re-arm burst mode */
}

bool PMW3360_Init(PMW3360_t *dev, uint16_t cpi) {
    dwt_init();

    /* Reset SPI port */
    ncs_high(dev);
    delay_us(50);
    ncs_low(dev);
    delay_us(50);
    ncs_high(dev);
    delay_us(50);

    write_reg(dev, REG_POWER_UP_RESET, 0x5AU);
    HAL_Delay(50);

    /* Clear residual motion registers */
    for (uint8_t reg = REG_MOTION; reg <= REG_DELTA_Y_H; reg++) {
        (void)read_reg(dev, reg);
    }

    upload_srom(dev);

    uint8_t prod_id = read_reg(dev, REG_PRODUCT_ID);
    uint8_t srom_id = read_reg(dev, REG_SROM_ID);
    uint8_t obs     = read_reg(dev, REG_OBSERVATION);

    write_reg(dev, REG_CONFIG2, 0x00U); /* Wired mode (disable Rest) */
    PMW3360_SetCPI(dev, cpi);

    return (prod_id == PMW3360_PRODUCT_ID) &&
           (srom_id == PMW3360_SROM_VER) &&
           ((obs & 0x40U) != 0U);
}

void PMW3360_ReadMotion(PMW3360_t *dev, PMW3360_Motion_t *out) {
    uint8_t cmd = REG_MOTION_BURST;
    /* 0=Motion, 1=Obs, 2=dX_L, 3=dX_H, 4=dY_L, 5=dY_H, 6=SQUAL */
    uint8_t buf[7] = {0};

    ncs_low(dev);
    delay_us(1);
    HAL_SPI_Transmit(dev->hspi, &cmd, 1, SPI_TIMEOUT_MS);
    delay_us(35); /* t_SRAD_MOTBR */
    HAL_SPI_Receive(dev->hspi, buf, sizeof(buf), SPI_TIMEOUT_MS);
    ncs_high(dev);
    delay_us(1);

    out->squal = buf[6];
    out->moved = (buf[0] & 0x80U) != 0U;

    if (out->moved) {
        out->dx = (int16_t)((uint16_t)(buf[3] << 8) | buf[2]);
        out->dy = (int16_t)((uint16_t)(buf[5] << 8) | buf[4]);
    } else {
        out->dx = 0;
        out->dy = 0;
    }
}

