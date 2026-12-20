/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2021 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under BSD 3-Clause license,
  * the "License"; You may not use this file except in compliance with the
  * License. You may obtain a copy of the License at:
  *                        opensource.org/licenses/BSD-3-Clause
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "gpio.h"
#include "led.h"
#include "key.h"
#include "adc.h"
#include "i2c.h"
#include "stdio.h"
#include "rtc.h"
#include "dac.h"
#include "usart.h"
#include "string.h"
#include "tim.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

//LED执行程序
__IO uint32_t ledTick = 0;
u8 led_ctrl = 0xff;
void LED_Process(void)
{
	if(uwTick - ledTick < 500) return;
	ledTick = uwTick;
	LED_Control(led_ctrl);
	led_ctrl = ~led_ctrl;
}


//按键执行程序
__IO uint32_t keyTick = 0;
void Key_Process(void)
{
	if(uwTick - keyTick < 10) return;
	keyTick = uwTick;
	
	Key_Read();

	if(Trg & 0x01)  //B1
	{
		LED_Control(0x01);
	}	
	if(Trg & 0x02)  //B2
	{
		LED_Control(0x02);
	}	
	if(Trg & 0x04)  //B3
	{
		LED_Control(0x04);
	}	
	if(Trg & 0x08)  //B4
	{
		LED_Control(0x10);
	}	
	//判断按键程序是否有问题
//	if(Trg)  //=if(Trg!=0)
//	{
//		LED_Control(Trg);
//	}
	
}

//ADC
u16 adc1_val,adc2_val;
float volt_r37,volt_r38,volt_mcp;
void ADC_Process(void)
{
	//RANK1-CHANNEL5
	HAL_ADC_Start(&hadc1);
	volt_mcp = HAL_ADC_GetValue(&hadc1)/4096.0f*3.3f;
	//RANK2-CHANNEL11
	HAL_ADC_Start(&hadc1);
	adc1_val = HAL_ADC_GetValue(&hadc1);
	volt_r38 = adc1_val/4096.0f*3.3f;

	//ADC2的采集
	HAL_ADC_Start(&hadc2);
	adc2_val = HAL_ADC_GetValue(&hadc2);  
	volt_r37 = adc2_val/4096.0f*3.3f;
}

//EEPROM
u8 val_24c02 = 0;
u8 startup_times = 0;

//MCP4017
u8 val_mcp = 0;

//RTC执行程序
RTC_TimeTypeDef rtc_time;
RTC_DateTypeDef rtc_date;

void RTC_Process()
{
	HAL_RTC_GetTime(&hrtc, &rtc_time, RTC_FORMAT_BIN);
	HAL_RTC_GetDate(&hrtc, &rtc_date, RTC_FORMAT_BIN);
}

//DAC
u16 dac_ch1_val, dac_ch2_val;
void DAC_Process()
{
	dac_ch1_val = (1.1f/3.3f*4095);
	
	HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, dac_ch1_val);  //0-->0v  4095-->3.3v  1365-->1.1v
	HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
}
//串口接收
u8 uart_buf[2];
u8 rx_buf[10];
u8 rx_cnt = 0;
__IO uint32_t uartTick = 0;

void RxIdle_Process()
{
	if(uwTick - uartTick < 50) return;
	uartTick = uwTick;
	//50ms执行一次
	rx_cnt = 0;
	memset(rx_buf,'\0',sizeof(rx_buf));  //清空接收缓存数组
}

//PWM捕获
u32 tim2_cnt1 = 0, tim2_cnt2 = 0, tim3_cnt1 = 0, tim3_cnt2 = 0;
u32 f40 = 0, f39 = 0;
u8 tim2_state = 0;  //0:开始计时 1:获取t1 2:获取t2
u8 tim3_state = 0;  //0:开始计时 1:获取t1 2:获取t2
float d40 = 0, d39 = 0;

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
	if(htim == &htim2)
	{
		if(tim2_state == 0)  //第一个上升沿产生，开始计时
		{
			__HAL_TIM_SetCounter(&htim2, 0);  //设置CNT为0.重新开始计时
			TIM2->CCER |= 0x02;  //下降沿中断,CC1P置为1
			tim2_state = 1;
		}
		else if(tim2_state == 1)  //获取T1,并改称上升沿中断
		{
			tim2_cnt1 = __HAL_TIM_GetCounter(&htim2);  //获取CNT(T1),对应CNT(us)
			TIM2->CCER &= ~0x02;  //上升沿中断,CC1P置为0
			tim2_state = 2;
		}
		else if(tim2_state == 2)  //第二个上升沿中断,获取T2（周期）
		{
			tim2_cnt2 = __HAL_TIM_GetCounter(&htim2);  //获取CNT(T2),对应CNT(us)
			f40 = 1000000/tim2_cnt2;  //R40调整的555频率
			d40 = tim2_cnt1*100.0f/tim2_cnt2;
			tim2_state = 0;
		}
		HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);  //开启TIM2_CH1的输入捕获中断
	}
	
	if(htim == &htim3)
	{
		if(tim3_state == 0)  //第一个上升沿产生，开始计时
		{
			__HAL_TIM_SetCounter(&htim3, 0);  //设置CNT为0.重新开始计时
			TIM3->CCER |= 0x02;  //下降沿中断,CC1P置为1
			tim3_state = 1;
		}
		else if(tim3_state == 1)  //获取T1,并改称上升沿中断
		{
			tim3_cnt1 = __HAL_TIM_GetCounter(&htim3);  //获取CNT(T1),对应CNT(us)
			TIM3->CCER &= ~0x02;  //上升沿中断,CC1P置为0
			tim3_state = 2;
		}
		else if(tim3_state == 2)  //第二个上升沿中断,获取T2（周期）
		{
			tim3_cnt2 = __HAL_TIM_GetCounter(&htim3);  //获取CNT(T2),对应CNT(us)
			f39 = 1000000/tim3_cnt2;  //R39调整的555频率
			d39 = tim3_cnt1*100.0f/tim3_cnt2;
			tim3_state = 0;
		}
		HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_1);  //开启TIM3_CH1的输入捕获中断
	}
}

//LCD执行程序
__IO uint32_t lcdTick = 0;

void LCD_Process(void)
{
	if(uwTick - lcdTick < 200) return;
	lcdTick = uwTick;
	
	u8 display_buf[20];
	sprintf((char*)display_buf,"%d",startup_times);
	LCD_DisplayStringLine(Line0,display_buf);
	
	sprintf((char*)display_buf,"MCP:%5.2f",volt_mcp);
	LCD_DisplayStringLine(Line2,display_buf);
	
	sprintf((char*)display_buf,"R37:%5.2f R38:%5.2f",volt_r37,volt_r38);
	LCD_DisplayStringLine(Line3,display_buf);
	
	sprintf((char*)display_buf,"%02d-%02d-%02d",rtc_time.Hours,rtc_time.Minutes,rtc_time.Seconds);
	LCD_DisplayStringLine(Line5,display_buf);
	
	sprintf((char*)display_buf,"T2: %05dHz, %4.1f%%",f40,d40);
	LCD_DisplayStringLine(Line7,display_buf);
	
	sprintf((char*)display_buf,"T3: %05dHz, %4.1f%%",f39,d39);
	LCD_DisplayStringLine(Line8,display_buf);
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */

int main(void)
{
  /* USER CODE BEGIN 1 */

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
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_RTC_Init();
  MX_DAC1_Init();
  MX_USART1_UART_Init();
  HAL_UART_Receive_IT(&huart1, uart_buf,1);  //开启串口接收中断
  MX_TIM2_Init();
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);  //开启TIM2_CH1的输入捕获中断
  MX_TIM3_Init();
  HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_1);  //开启TIM3_CH1的输入捕获中断
  MX_TIM17_Init();
  HAL_TIM_PWM_Start(&htim17,TIM_CHANNEL_1);
  TIM17->ARR = 499;  //周期是500us,对应频率2kHz
  TIM17->CCR1 = 250;  //50%占空比
  MX_TIM16_Init();
  HAL_TIM_PWM_Start(&htim16,TIM_CHANNEL_1);

  /* USER CODE BEGIN 2 */
	
  LCD_Init();
  LED_Control(0x00);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	
	LCD_Clear(Blue);
	LCD_SetBackColor(Blue);
	LCD_SetTextColor(White);
	
	//EEPROM
	I2CInit();
	startup_times = EEPROM_Read(0x20);
	EEPROM_Write(0x20,++startup_times);
	
	//MCP4017
	MCP4017_Write(0x7f);
	val_mcp = MCP4017_Read();
	//串口发送
//	HAL_UART_Transmit(&huart1,(unsigned char *)"hello world \r\n",sizeof("hello world \r\n")-1,50);
//	HAL_UART_Transmit(&huart1,(unsigned char *)"hello world \r\n",sizeof("hello world \r\n")-1,50);
	printf("hello world\r\n");
	printf("N: %d \r\n",123);
	printf("N: %f \r\n",3.1415);
  while (1)
  {
    /* USER CODE END WHILE */
    /* USER CODE BEGIN 3 */
	//LED_Process();
	Key_Process();
	ADC_Process();
	RTC_Process();
	LCD_Process();
	DAC_Process();
	RxIdle_Process();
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};


  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);
  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV2;
  RCC_OscInitStruct.PLL.PLLN = 20;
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the peripherals clocks
  */
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART1|RCC_PERIPHCLK_ADC12;
  PeriphClkInit.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
  PeriphClkInit.Adc12ClockSelection = RCC_ADC12CLKSOURCE_SYSCLK;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
//串口接收回调函数
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	uartTick = uwTick;  //重新开始计时50ms
	//接收3个字节长度数据，uart_buf[0]写入EEPROM,uart_buf[1]控制LED...
	rx_buf[rx_cnt++] = uart_buf[0];
	if(uart_buf[0] == '\n')  //接收到换行符作为结束
	{
		rx_cnt = 0;
		LED_Control(rx_buf[1]);
	}
	HAL_UART_Receive_IT(&huart1, uart_buf,1);  //开启下一次串口接收
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */

  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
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
     tex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
