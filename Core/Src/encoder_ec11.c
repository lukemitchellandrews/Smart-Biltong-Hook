/* Includes ------------------------------------------------------------------*/
#include "encoder_ec11.h"
#include "i2c.h"

/* Defines ------------------------------------------------------------------*/
#define SEESAW_ADDR (0x36 << 1)

#define SEESAW_ENCODER_BASE 0x11
#define SEESAW_ENCODER_INTENSET 0x10
#define SEESAW_ENCODER_POSITION 0x30
#define SEESAW_ENCODER_DELTA 0x40

#define SEESAW_GPIO_BASE 0x01
#define SEESAW_GPIO_DIRSET_BULK 0x02
#define SEESAW_GPIO_DIRCLR_BULK 0x03
#define SEESAW_GPIO_BULK 0x04
#define SEESAW_GPIO_BULK_SET 0x05
#define SEESAW_GPIO_PULLENSET 0x0B
#define SEESAW_GPIO_INTENSET 0x08
#define SEESAW_GPIO_INTFLAG 0x0A

#define SEESAW_STATUS_BASE 0x00
#define SEESAW_STATUS_SWRST 0x7F
#define SEESAW_STATUS_VERSION 0x02

#define STATUS_HW_ID 0x01

#define PUSH_BUTTON_PIN 24

#define DEF_TIMEOUT 1000

#define BTN_POLL_MS 20
#define LONG_PRESS_MS  800

/* Helper Methods ------------------------------------------------------------------*/
static bool button_down = false;
static bool long_sent = false;
static uint32_t down_since = 0;
static uint32_t last_button_poll = 0;

static uint32_t BE_uint8buf_to_uint32(uint8_t* buf) {
	return ((uint32_t)(buf[0]) << 24) | ((uint32_t)(buf[1]) << 16) | ((uint32_t)(buf[2]) << 8) | (uint32_t)(buf[3]);
}

static HAL_StatusTypeDef ss_read(uint8_t mod_reg_addr, uint8_t fn_reg_addr, uint8_t *buf, uint16_t n) {
    uint8_t reg[2] = {mod_reg_addr, fn_reg_addr};
    if (HAL_I2C_Master_Transmit(&hi2c1, SEESAW_ADDR, reg, 2, DEF_TIMEOUT) != HAL_OK) {
    	return HAL_ERROR;
    }

    HAL_Delay(1);
    return HAL_I2C_Master_Receive(&hi2c1, SEESAW_ADDR, buf, n, DEF_TIMEOUT);
}

static HAL_StatusTypeDef ss_write(uint8_t mod, uint8_t fn, const uint8_t *data, uint16_t n) {
    uint8_t tx[6] = {mod, fn};
    memcpy(&tx[2], data, n);               // n <= 4
    return HAL_I2C_Master_Transmit(&hi2c1, SEESAW_ADDR, tx, n + 2, DEF_TIMEOUT);
}

static HAL_StatusTypeDef ss_sw_reset(void) {
    uint8_t rst = 0xFF;
    if (ss_write(SEESAW_STATUS_BASE, SEESAW_STATUS_SWRST, &rst, 1) != HAL_OK) {
        return HAL_ERROR;
    }

    // Chip reboots and NACKs for a while; poll like Adafruit's begin() does
    for (int i = 0; i < 10; i++) {
        HAL_Delay(10);
        if (HAL_I2C_IsDeviceReady(&hi2c1, SEESAW_ADDR, 1, DEF_TIMEOUT) == HAL_OK) {
            return HAL_OK;
        }
    }
    return HAL_TIMEOUT;
}

/* Driver Methods ------------------------------------------------------------------*/
HAL_StatusTypeDef SEESAW_Init(void) {
	if (HAL_I2C_IsDeviceReady(&hi2c1, SEESAW_ADDR, 10, DEF_TIMEOUT) != HAL_OK) {
		return HAL_ERROR;
	}
	if (ss_sw_reset() != HAL_OK) return HAL_ERROR;

	// Set Seesaw Pin to Input
	uint8_t pin_tx[] = {0x01, 0x00, 0x00, 0x00};
	if (ss_write(SEESAW_GPIO_BASE, SEESAW_GPIO_PULLENSET, &pin_tx[0], 4) != HAL_OK) return HAL_ERROR;
	if (ss_write(SEESAW_GPIO_BASE, SEESAW_GPIO_DIRCLR_BULK, &pin_tx[0], 4) != HAL_OK) return HAL_ERROR;
	if (ss_write(SEESAW_GPIO_BASE, SEESAW_GPIO_BULK_SET, &pin_tx[0], 4) != HAL_OK) return HAL_ERROR;

	// GPIO Interrupt
	if (ss_write(SEESAW_GPIO_BASE, SEESAW_GPIO_INTENSET, &pin_tx[0], 4) != HAL_OK) return HAL_ERROR;

	// Enable encoder interrupt
	uint8_t encoder_tx = 0x01;
	if (ss_write(SEESAW_ENCODER_BASE, SEESAW_ENCODER_INTENSET, &encoder_tx, 1) != HAL_OK) return HAL_ERROR;

	return HAL_OK;
}

/* This function gets the difference between the encoder's current position and its position the last
 * time this function was called.
 */
int32_t encoder_GetDiff(void) {
    uint8_t buf[4];
    if (ss_read(SEESAW_ENCODER_BASE, SEESAW_ENCODER_DELTA, buf, 4) != HAL_OK) {
    	for (int i = 0; i < 4; i++) {
    		buf[i] = 0;
    	}
    }
    return BE_uint8buf_to_uint32(buf);
}

/* This function gets the encoder's current position. */
int32_t encoder_get_pos(void) {
	uint8_t buf[4];
	if (ss_read(SEESAW_ENCODER_BASE, SEESAW_ENCODER_POSITION, buf, 4) != HAL_OK) {
		for (int i = 0; i < 4; i++) {
			buf[i] = 0;
		}
	}
    return BE_uint8buf_to_uint32(buf);
}

bool encoder_pressed(void) {
    uint8_t buf[4];
    if (ss_read(SEESAW_GPIO_BASE, SEESAW_GPIO_BULK, buf, 4) != HAL_OK) {
    	return false;
    }
    uint32_t gpio_read = BE_uint8buf_to_uint32(buf);
    return !(gpio_read & (1UL << PUSH_BUTTON_PIN));
}

void encoder_ReadIntFlags(void) {
	uint8_t buf[4];
	ss_read(SEESAW_GPIO_BASE, SEESAW_GPIO_INTFLAG, buf, 4);
}

Encoder_Event encoder_poll(bool int_fired) {
	Encoder_Event ev = {0};

	if (int_fired) {
		ev.steps = encoder_GetDiff();
		encoder_ReadIntFlags();
	}

	// button being held has to be polled to time the long press
	if (int_fired || (button_down && HAL_GetTick() - last_button_poll >= BTN_POLL_MS)) {
		last_button_poll = HAL_GetTick();
		bool pressed_now = encoder_pressed();

		if (!button_down && pressed_now) {
			// Button was just pressed
			button_down = true;
			down_since = HAL_GetTick();
			long_sent = false;
		} else if (button_down && pressed_now) {
			// Long press case
			if  (!long_sent && HAL_GetTick() - down_since >= LONG_PRESS_MS) {
				ev.long_press = true;
				long_sent = true;
			}
		} else if (button_down && !pressed_now) {
			// Short press case
			if (!long_sent) {
				ev.short_press = true;
			}
			button_down = false;

		}
	}
	return ev;
}
