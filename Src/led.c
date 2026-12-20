#include "led.h"


void LED_Control(u8 led_ctrl)
{
	HAL_GPIO_WritePin(GPIOC,0xff00,GPIO_PIN_SET);  //让PC8-15输出高电平,熄灭所有灯
	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_2,GPIO_PIN_SET);  //打开锁存器
	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_2,GPIO_PIN_RESET);  //关闭锁存器
	
	//根据led_ctrl点亮对应led
	HAL_GPIO_WritePin(GPIOC,led_ctrl<<8,GPIO_PIN_RESET);  //根据led_ctrl点亮led
	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_2,GPIO_PIN_SET);  //打开锁存器
	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_2,GPIO_PIN_RESET);  //关闭锁存器
}
