#include "bme688.h"
#include "bme68x.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c1;
static uint8_t sensor_addr = 0x77;
static struct bme68x_dev handler;
static struct bme68x_conf settings;

static int8_t bme68x_i2c_read(uint8_t reg_addr, uint8_t *reg_data, uint32_t size, void *address){
	// hal expects shifted for r/w bit
	return HAL_I2C_Mem_Read(&hi2c1, *(uint8_t *)address << 1, reg_addr, I2C_MEMADD_SIZE_8BIT, reg_data, size, 100);
}

static int8_t bme68x_i2c_write(uint8_t reg_addr, const uint8_t *reg_data, uint32_t size, void *address){
	return HAL_I2C_Mem_Write(&hi2c1, *(uint8_t *)address << 1, reg_addr, I2C_MEMADD_SIZE_8BIT, (uint8_t *)reg_data, size, 100);
}

static void bme68x_delay_us(uint32_t time, void *address){
	HAL_Delay((time + 999)/ 1000);
}

int bme688_read(float *temperature, float *humidity){
	struct bme68x_data bmeData;
	uint8_t n = 0;
	int8_t rslt = 0;

	// set forced mode as opposed to parallel since we won't be using gas sensors
	// page 17 of bosch BME688 datasheet
	rslt = bme68x_set_op_mode(BME68X_FORCED_MODE, &handler);

	if (rslt != BME68X_OK){
		return rslt;
	}

	handler.delay_us(bme68x_get_meas_dur(BME68X_FORCED_MODE, &settings, &handler), handler.intf_ptr);
	rslt = bme68x_get_data(BME68X_FORCED_MODE, &bmeData, &n, &handler);

	if (rslt != BME68X_OK){
		return rslt;
	}

	// measurement data wasn't retrieved
	if (n == 0){
		return -1;
	}

	*temperature = bmeData.temperature;
	*humidity = bmeData.humidity ;
	return BME68X_OK;
}

int bme688_init(void){
	int8_t rslt;

	handler.intf = BME68X_I2C_INTF;
	handler.read = bme68x_i2c_read;
	handler.write = bme68x_i2c_write;
	handler.delay_us = bme68x_delay_us;
	handler.intf_ptr = &sensor_addr;
	handler.amb_temp = 22; // room temp
	settings.os_hum = BME68X_OS_16X ;
	settings.os_temp = BME68X_OS_2X;
	settings.os_pres = BME68X_OS_NONE;
	settings.filter = BME68X_FILTER_OFF;
	settings.odr = BME68X_ODR_NONE;


	if((bme68x_init(&handler) != BME68X_OK)|| (bme68x_set_conf(&settings, &handler) != BME68X_OK)){
		return -1;
	}

	struct bme68x_heatr_conf heatr = {0};
	heatr.enable = BME68X_DISABLE; // disable heating b/c it'll draw more power

	rslt = bme68x_set_heatr_conf(BME68X_FORCED_MODE, &heatr, &handler);

	if (rslt != BME68X_OK){
			return rslt;
		}

	return BME68X_OK;
}
