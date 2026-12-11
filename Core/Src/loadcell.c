#include "loadcell.h"
#include <math.h>
#include <stdio.h>
static int32_t tare_offset = 0;
static float counts_per_gram = -435.983f; // measured, datasheet value is -430.0f

/*
 * To get values from the load cell the following steps are needed:
 * 1. Wait until the HX711 pulls DATA LOW, indicating a measurement is ready.
 * 2. Generate 24 clock pulses.
 * 3. Read one bit from DATA for each clock pulse.
 * 4. Send a 25th clock pulse to select channel A with a gain of 128 for the next conversion.
 * 5. Convert the received 24 bits as a signed integer.
 */

// pins for HX711 (using D5/PE9 & D6/PE11)
#define DATA_PORT GPIOE
#define DATA_PIN GPIO_PIN_11
#define CLK_PORT GPIOE
#define CLK_PIN GPIO_PIN_9

float last_value = 0.0f;

// small delay for the clock pulses
static void clockDelay(void) {
	for (volatile uint32_t i = 0; i < 32; i++) {
		__NOP();
	}
}

void loadCellInit(void) {
	// clock needs to start low
	HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_RESET);
}

HAL_StatusTypeDef loadCellRead(int32_t *value) {

	uint32_t raw_value = 0;
	uint32_t start_time = HAL_GetTick();

	// wait until HX711 pulls data low (ready to read)
	while (HAL_GPIO_ReadPin(DATA_PORT, DATA_PIN) == GPIO_PIN_SET) {

		// timeout so dont get stuck here forever
		if ((HAL_GetTick() - start_time) >= 1000) {
			return HAL_TIMEOUT;
		}
	}

	// dont want an interupt leaving the clock high for too long
	uint32_t interrupt_state = __get_PRIMASK();
	__disable_irq();

	clockDelay();

	// read in the 24 bits of data
	for (int i = 0; i < 24; i++) {

		HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_SET);

		clockDelay();

		// shift previous bits left to make space for next bit
		raw_value = raw_value << 1U;

		if (HAL_GPIO_ReadPin(DATA_PORT, DATA_PIN) == GPIO_PIN_SET) {
			raw_value = raw_value | 1U;
		}

		HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_RESET);

		clockDelay();
	}

	// 3 additional pulses for channel A and gain of 64
	for (int i = 0; i < 3; i++) {

	    HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_SET);
	    clockDelay();

	    HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_RESET);
	    clockDelay();

	}

//	// 25th clock pulse for channel A and gain of 128
//	HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_SET);
//
//	clockDelay();
//
//	HAL_GPIO_WritePin(CLK_PORT, CLK_PIN, GPIO_PIN_RESET);
//
//	clockDelay();

	__set_PRIMASK(interrupt_state);

	// convert signed 24 bit value to signed 32 bit value
	if (raw_value & 0x800000U) {
		*value = (int32_t)raw_value - 16777216;
	}
	else {
		*value = (int32_t)raw_value;
	}

	return HAL_OK;

}


// Returns the average of a specified number of readings
static HAL_StatusTypeDef loadCellAverage(int samples, int32_t *average) {

    int64_t sum = 0;
    int32_t value;

    for (int i = 0; i < samples; i++) {

        if (loadCellRead(&value) != HAL_OK) {
            return HAL_ERROR;
        }

        sum += value;
    }

    *average = (int32_t)(sum / samples);

    return HAL_OK;
}

// Sets the current weight to zero
HAL_StatusTypeDef loadCellTare(void) {
	// edit var in place
    return loadCellAverage(10, &tare_offset);
}

// Returns the current weight in grams
float loadCellGetWeight(void) {

    int32_t raw_value;

    if (loadCellRead(&raw_value) != HAL_OK) {
        printf("Load cell error");
        return last_value;
    }
    printf("Value: %d\r\n", -1*(raw_value - tare_offset));

    if (((raw_value - tare_offset) / counts_per_gram)<25.0f) {
    	last_value = 0.0f;
    	return 0.0f;
    }

    last_value = (raw_value - tare_offset) / counts_per_gram;

    return (raw_value - tare_offset) / counts_per_gram;
}
