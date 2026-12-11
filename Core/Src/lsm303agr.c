/* Includes ------------------------------------------------------------------*/
#include "lsm303agr.h"
#include "i2c.h"
#include <stdio.h>

/* Defines ------------------------------------------------------------------*/
#define ACCEL_I2C_BASE_ADDR 0b00110010UL
#define MAG_I2C_BASE_ADDR 0b00111100UL

#define CTRL_REG1_A_BASE_ADDR 0x20
#define CTRL_REG1_A_REG_AXIS_EN 0b01010111

#define OUT_X_L_A_ADDR 0x28
#define OUT_Y_L_A_ADDR 0x2AU
#define OUT_Z_L_A_ADDR 0x2CU

#define TOTAL_AXIS_BYTES 6

#define AUTO_INC_SUB 0x80

#define TIMEOUT_I2C1 1000UL

#define USED_SENSITIVITY 0.0039F

#define SAMPLES 25
#define SAMPLE_PERIOD_MS    20
#define STILL_RANGE_G       0.03F
#define STILL_THRESHOLD_MS     1000

/* State ------------------------------------------------------------------*/
static Accel_Reading samples[SAMPLES];
static uint8_t curr_idx = 0;
static uint8_t curr_count = 0;
static uint32_t last_sample_tick = 0;
static uint32_t still_since_tick = 0;

static float accepted_error = 0.15;

static float upright_reading_X = 0.0;
static float upright_reading_Y = 1.0;
static float upright_reading_Z = 0.0;

/* Helper Methods ------------------------------------------------------------------*/
static uint8_t Samples_Within_Threshold(void) {
	float max_X = samples[0].X;
	float min_X = samples[0].X;

	float max_Y = samples[0].Y;
	float min_Y = samples[0].Y;

	float max_Z = samples[0].Z;
	float min_Z = samples[0].Z;

	for (int i = 0; i < curr_count; i++) {
		if (samples[i].X > max_X) {
			max_X = samples[i].X;
		}
		if (samples[i].X < min_X) {
			min_X = samples[i].X;
		}

		if (samples[i].Y > max_Y) {
			max_Y = samples[i].Y;
		} else if (samples[i].Y < min_Y) {
			min_Y = samples[i].Y;
		}

		if (samples[i].Z > max_Z) {
			max_Z = samples[i].Z;
		} else if (samples[i].Z < min_Z) {
			min_Z = samples[i].Z;
		}
	}

	if (max_X - min_X < STILL_RANGE_G && max_Y - min_Y < STILL_RANGE_G
			&& max_Z - min_Z < STILL_RANGE_G) {
		return 1;
	} else {
		return 0;
	}
}

/* Driver Methods ------------------------------------------------------------------*/
HAL_StatusTypeDef LSM_303AGR_Init(void) {
	uint8_t transmit_buffer[2];

	transmit_buffer[0] = CTRL_REG1_A_BASE_ADDR;
	transmit_buffer[1] = CTRL_REG1_A_REG_AXIS_EN;

	if (HAL_I2C_Master_Transmit(&hi2c1, ACCEL_I2C_BASE_ADDR, transmit_buffer, 2,
	TIMEOUT_I2C1) != HAL_OK)
		return HAL_ERROR;
	HAL_Delay(100);

	return HAL_OK;
}

HAL_StatusTypeDef LSM_303AGR_ReadXYZ(Accel_Reading *Reading) {

	uint8_t transmit_buffer[] = { OUT_X_L_A_ADDR | AUTO_INC_SUB };
	uint8_t rec_buffer[6];

	if (HAL_I2C_Master_Transmit(&hi2c1, ACCEL_I2C_BASE_ADDR, transmit_buffer, 1,
			TIMEOUT_I2C1) != HAL_OK) {
		return HAL_ERROR;
	}

	if (HAL_I2C_Master_Receive(&hi2c1, ACCEL_I2C_BASE_ADDR, rec_buffer,
			TOTAL_AXIS_BYTES, TIMEOUT_I2C1) != HAL_OK) {
		return HAL_ERROR;
	}

	int16_t x_axis_raw = (rec_buffer[1] << 8) + (rec_buffer[0]);
	int16_t y_axis_raw = (rec_buffer[3] << 8) + (rec_buffer[2]);
	int16_t z_axis_raw = (rec_buffer[5] << 8) + (rec_buffer[4]);

	x_axis_raw >>= 6;
	y_axis_raw >>= 6;
	z_axis_raw >>= 6;

	Reading->X = x_axis_raw * USED_SENSITIVITY;
	Reading->Y = y_axis_raw * USED_SENSITIVITY;
	Reading->Z = z_axis_raw * USED_SENSITIVITY;

	return HAL_OK;
}

void accel_update(void) {
	if (HAL_GetTick() - last_sample_tick < SAMPLE_PERIOD_MS) {
		return;
	}

	Accel_Reading curr_reading;
	if (LSM_303AGR_ReadXYZ(&curr_reading) != HAL_OK) {
		printf("Accel reading failed :(\r\n");
		return;
	} else {
		//printf("x: %.3f y: %.3f z: %.3f\r\n",curr_reading.X,curr_reading.Y,curr_reading.Z);
	}
	last_sample_tick = HAL_GetTick();

	samples[curr_idx] = curr_reading;
	curr_idx = (curr_idx + 1) % SAMPLES;

	if (curr_count < SAMPLES) {
		curr_count += 1;
	}

	if (Samples_Within_Threshold() && curr_count >= SAMPLES) {
		if (still_since_tick == 0) {
			still_since_tick = HAL_GetTick();
		}
	} else {
		still_since_tick = 0;
	}

}

uint8_t is_accel_upright(void) {
	Accel_Reading Reading = samples[(curr_idx + SAMPLES - 1) % SAMPLES];

	float min_upright_X = (upright_reading_X - accepted_error);
	float max_upright_X = (upright_reading_X + accepted_error);

	float min_upright_Y = (upright_reading_Y - accepted_error);
	float max_upright_Y = (upright_reading_Y + accepted_error);

	float min_upright_Z = (upright_reading_Z - accepted_error);
	float max_upright_Z = (upright_reading_Z + accepted_error);

	return (Reading.X >= min_upright_X
			&& Reading.X <= max_upright_X
			&& Reading.Y >= min_upright_Y
			&& Reading.Y <= max_upright_Y
			&& Reading.Z >= min_upright_Z
			&& Reading.Z <= max_upright_Z);
}

void recalibrate_upright(void) {
	accel_update();
	Accel_Reading Reading = samples[(curr_idx + SAMPLES - 1) % SAMPLES];

	upright_reading_X = Reading.X;
	upright_reading_Y = Reading.Y;
	upright_reading_Z = Reading.Z;
}

uint8_t is_accel_still(void) {
	if (curr_count < SAMPLES) {
		return 0;
	} else if (still_since_tick
			!= 0 && HAL_GetTick() - still_since_tick > STILL_THRESHOLD_MS) {
		return 1;
	} else {
		return 0;
	}
}
