/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "bme688.h"
#include <stdio.h>
#include <string.h>
#include "oled_ssd1309.h"
#include "encoder_ec11.h"
#include "biltong_hook.h"
#include "biltong_ui.h"
#include "lsm303agr.h"
#include "loadcell.h"
#include "drying.h"
#include <math.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DRAW_COOLDOWN 250
#define RATE_SAMPLE_COOLDOWN 200
#define RATE_SAMPLES 1000

// definitions for setting options
#define GO_BACK 0x00
#define SET_TARGET_PERCENTAGE 0x01
#define RESET_TARE 0x02
#define START_NEW_BATCH 0x03
#define SWAP_TEMP_UNIT 0x04
#define SET_UPRIGHT 0x05
#define DRYING_SAMPLE 600000UL //10mins
#define DRYING_PRED 3600000UL //1hour

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

bool is_c = true;

float original_weight = 1000.0f;
float target_percent = 45.0f;

uint32_t start_time= 0;
uint32_t last_sample = 0;
uint32_t last_prediction = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

int __io_putchar(int ch)
{
	HAL_UART_Transmit(&hlpuart1, (uint8_t *)&ch, 1, 10);
	return ch;
}

volatile bool encoder_int_flag = false;

volatile uint8_t screen_flag = Home_Page;

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
	if (GPIO_Pin == ENC_INT_Pin) {
		encoder_int_flag = true;
	}
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
		Biltong_Hook hook = { .init_mass_g = 0, .curr_mass_g = 0,
				.target_loss_pct = 45, .eta_min = 2280, .temp_c = 24.0f, .hum_pct =
						48.0f };

		uint32_t last_draw = 0;

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_LPUART1_UART_Init();
  /* USER CODE BEGIN 2 */

  if (bme688_init() != 0){
	  printf("BME688 Initialization Failed\r\n");
  }

  HAL_Delay(2);

  loadCellInit();
  HAL_Delay(1000);
  printf("Taring load cell...\r\n");
  if (loadCellTare() == HAL_OK) {
  	printf("Tare complete!\r\n");
  } else {
  	printf("Tare failed!\r\n");
  }

  if (SEESAW_Init() != HAL_OK) {
  	printf("Seesaw initialization failed\r\n");
  }
  if (LSM_303AGR_Init() != HAL_OK) {
  	printf("Accelerator init failed\r\n");
  }

  accel_update();
  recalibrate_upright();

  printf("SCL=%d SDA=%d\r\n",
		  HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_8),
  	      HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9));

  printf("scan start\r\n");
  for (uint8_t a = 1; a < 128; a++) {
	  if (HAL_I2C_IsDeviceReady(&hi2c1, a << 1, 2, 10) == HAL_OK){
		  printf("I2C device at 0x%02X\r\n", a);
	  }
  }
  printf("scan done\r\n");

  OLED_Power_On();

  float weight = loadCellGetWeight();
  if (isfinite(weight)){
	  hook.init_mass_g = weight;
	  hook.curr_mass_g = weight;
  } else {
	  printf("Invalid loadcell readings");
  }
  //hook.init_mass_g = loadCellGetWeight();
  //hook.curr_mass_g = hook.init_mass_g;

  HAL_Delay(1000);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	if (HAL_GetTick() - last_draw >= DRAW_COOLDOWN) {
		// Update Readings
		accel_update();
		//recalibrate_upright();

		last_draw = HAL_GetTick();

		const char *status = "";
		if (!is_accel_upright()) {
			status = "Not upright";
		} else if (!is_accel_still()) {
			status = "Hook moving";
		}


		float weight = loadCellGetWeight();
		if (isfinite(weight) && weight >= 0.0f) {
		    hook.curr_mass_g = weight;

		    // check not neg
		    if (original_weight > 0.0f) {
		        uint32_t time_now = HAL_GetTick();
		        target_percent = 100.0f - hook.target_loss_pct;

		        // Store a sample every DRYING_SAMPLE amount of time
		        if (time_now - last_sample >= DRYING_SAMPLE) {
		            float time_hours = (time_now - start_time) / 3600000.0f;
		            dryingStoreSample(time_hours, weight);
		            last_sample = time_now;
		        }

		        // Update drying model every DRYING_PRED amount of time
		        if (time_now - last_prediction >= DRYING_PRED) {
		            dryingUpdatePrediction();
		            last_prediction = time_now;
		        }

		        // Calculate ETA in minutes
		        float eta = dryingGetETA(weight);

		        if (isfinite(eta)) {
		            hook.eta_min = (int32_t)(eta * 60.0f);
		        } else {
		            hook.eta_min = -1;
		        }
		    }
		}
		else {
			  printf("Invalid loadcell readings");
		 }




		float temperature;
		float humidity;

		//Read thermal sensor data
		if (bme688_read(&temperature, &humidity) != 0){
			printf("BME688 Reading Failed\r\n");
		}
		else{
			//printf("Temperature: %.2f, Humidity: %.2f\r\n", temperature, humidity);
			if (!is_c){
				temperature = (temperature * 1.8f) + 32.0f;
			}
			hook.temp_c = temperature;
			hook.hum_pct = humidity;
		}

		if (screen_flag == Home_Page) {
			UI_DrawHome(&hook, status);
		} else if (screen_flag == Settings_Page){
			UI_DrawSettings();
		} else {
			UI_DrawTargetPercentage(hook.target_loss_pct);
		}
	}

	// Using HAL_GPIO_ReadPin since fast scrolls sometimes cause a missed edge
	bool fired = encoder_int_flag || HAL_GPIO_ReadPin(ENC_INT_GPIO_Port, ENC_INT_Pin) == GPIO_PIN_RESET;
	encoder_int_flag = false;
	Encoder_Event ev = encoder_poll(fired);

	if (ev.short_press || ev.long_press) {
		if (screen_flag == Home_Page) {
			screen_flag = Settings_Page;
		} else if (screen_flag == Settings_Page) {
			uint8_t selected_opt = UI_GetSelectedOption();
			if (selected_opt == Set_Target_Percentage){
				screen_flag = Target_Page;
			}
			else if(selected_opt == Go_Back){
				screen_flag = Home_Page;
			}
			else if (selected_opt == Start_New_Batch){
				// change original weight to new weight
			    float weight = loadCellGetWeight();

			    if (isfinite(weight) && weight > 0.0f) {
			        original_weight = weight;
			        hook.init_mass_g = weight;
			        hook.curr_mass_g = weight;
			        target_percent = 100.0f - hook.target_loss_pct;
			        start_time = HAL_GetTick();
			        last_sample = start_time;
			        last_prediction = start_time;
			        dryingInit();
			    }

			    screen_flag = Home_Page;
			}
			else if (selected_opt == Reset_Tare){
				loadCellTare();
				screen_flag = Home_Page;
			}
			else if (selected_opt == Swap_Temp_Unit){
				if (is_c){
					is_c = false;
				} else{
					is_c = true;
				}
				screen_flag = Home_Page;
			}
			else{

				recalibrate_upright();
				screen_flag = Home_Page;
			}
		} else if (screen_flag == Target_Page){
			screen_flag = Settings_Page;
		}

		last_draw = 0;
	}

	if (ev.steps && screen_flag == Settings_Page) {
		UI_UpdateSelectedOption(ev.steps);
	}

	if (ev.steps && screen_flag == Target_Page) {
		if (hook.target_loss_pct + ev.steps > 100) {
			hook.target_loss_pct = 100;
		} else if ( ev.steps < 0 && (-ev.steps) > hook.target_loss_pct) {
			hook.target_loss_pct = 0;
		} else {
			hook.target_loss_pct += ev.steps;
		}
		UI_DrawTargetPercentage(hook.target_loss_pct);
	}

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 16;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
