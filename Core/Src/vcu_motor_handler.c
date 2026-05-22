#include <stm32l476xx.h>

#include <main.h>
#include <stdio.h>
#include <stdint.h>

#include <math.h>

#define VCU_TS_ACTIVE 0
#define VCU_READY_TO_DRIVE 1
#define VCU_LOG_DATA 2

#define ADC_BUFFER_LENGTH 4

#define ADC_APPS1 0
#define ADC_APPS2 1
#define ADC_BPS   2

#define VREF ((float)3.3)
#define APPS1_PWR ((float)3.3)
#define APPS2_PWR ((float)3.3)

#define BPS_THRESHOLD 1500

extern ADC_HandleTypeDef hadc1;
extern DAC_HandleTypeDef hdac1;
extern TIM_HandleTypeDef htim2;

extern uint8_t vcu_mount_disk();
extern uint8_t vcu_write_disk(char* buff);

static uint8_t vcuStatus;
uint16_t adcBuffer[ADC_BUFFER_LENGTH];

static uint8_t apps1_perc, apps2_perc;
static uint16_t apps_out;

static uint8_t play_rtds;

static volatile inline uint8_t apps_in_percent(uint16_t apps, float pwr){
	uint16_t power_dig = (uint16_t)((pwr/VREF)*4095.0);
	// uint8_t raw = (100.0*(3.3*(float)apps)/(4096.0*pwr));
	// printf("%d\n", (*apps));
	// printf("%f\n", (((float)power_dig)/VREF));
	uint8_t raw = (uint8_t)((float)((apps)/power_dig) * (float)100);
	return raw;
	// return 100*raw/65;
}

static void play_note(uint32_t freq) {
    if (freq == 0) {
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
        return;
    }
    uint32_t arr_value = (1000000 / freq) - 1;

    __HAL_TIM_SET_AUTORELOAD(&htim2, arr_value);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, arr_value / 2);

    __HAL_TIM_SET_COUNTER(&htim2, 0);
}

void vcu_play_rtds(uint16_t tone){
	if(play_rtds){
		printf("\n PLAYING RTDS\n");
		/*
		HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
		HAL_Delay(2000);
		HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
		*/

		// mariooooo
		uint32_t melody[] = {
		  659, 659, 0, 659, 0, 523, 659, 0, 784, 0, 392
		};

		uint32_t duration[] = {
		  150, 150, 50, 150, 50, 150, 150, 50, 150, 150, 150
		};
		HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);

		for (int i = 0; i < 11; i++) {
			play_note(melody[i]);
		    HAL_Delay(duration[i]);
		    play_note(0);
		    HAL_Delay(20);
		}
		printf("\n FINISHED PLAYING RTDS\n");
	}
	play_rtds = 0;
}

uint8_t vcu_motor_handler_init(){
	HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adcBuffer, ADC_BUFFER_LENGTH);
	HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
	return 0;
}

const uint16_t* vcu_motor_handler_get_adc(){
	return adcBuffer;
}

void vcu_motor_handler_run(){
	if(HAL_GPIO_ReadPin(TS_ACTIVE_GPIO_Port, TS_ACTIVE_Pin) == GPIO_PIN_RESET)
		vcuStatus |= ( 1 << VCU_TS_ACTIVE);
	else {
		vcuStatus &= ~(1 << VCU_TS_ACTIVE);
		vcuStatus &= ~(1 << VCU_READY_TO_DRIVE);
	}

	if(HAL_GPIO_ReadPin(START_LOGGING_GPIO_Port, START_LOGGING_Pin) == GPIO_PIN_SET){
		vcuStatus |= (1 << VCU_LOG_DATA);
	} else vcuStatus &= ~(1 << VCU_LOG_DATA);

	// apps1_perc = apps_in_percent(adcBuffer[0], 1.8);
	// modern problems require mdern solutions
	apps1_perc = ((float)adcBuffer[0])/((APPS1_PWR/3.3)*4095.0) * 100 * 2 - 4;
	// apps2_perc = apps_in_percent(adcBuffer[1], 3.3);
	apps2_perc = ((float)adcBuffer[1])/((APPS2_PWR/3.3)*4095.0) * 100;

	if(abs(apps1_perc - apps2_perc) > 10) {
		vcuStatus &= ~(1 << VCU_READY_TO_DRIVE);
		play_rtds = 0;
	}

	vcu_play_rtds(0);

	// power mode settings
	apps_out = (vcuStatus & (1 << VCU_READY_TO_DRIVE))?
			((adcBuffer[0] + adcBuffer[1])/2) : 0;
	apps_out *= ((float)apps_in_percent(adcBuffer[3], 5))/100.0;
	HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, apps_out);

	// debug logs

	printf("BPS: %d", adcBuffer[2]);
	printf("\tAPP1: %d", apps1_perc);
	printf("\tAPP2: %d", apps2_perc);
	printf("\tPOT: %f", ((float)apps_in_percent(adcBuffer[3], 5))/100.0);
	printf("\t delta: %d", abs(apps1_perc - apps2_perc));
	printf("\tVCU Status: %d", vcuStatus);
	printf("\tAPPS_OUT: %d\n", apps_out);


	// activate indicators
	if(vcuStatus & (1 << VCU_READY_TO_DRIVE))
		HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_SET);
	else HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_RESET);

	if(vcuStatus & (1 << VCU_LOG_DATA)){
		HAL_GPIO_WritePin(IS_LOGGING_GPIO_Port, IS_LOGGING_Pin, GPIO_PIN_SET);
	} else HAL_GPIO_WritePin(IS_LOGGING_GPIO_Port, IS_LOGGING_Pin, GPIO_PIN_RESET);

	if(vcuStatus & (1 << VCU_READY_TO_DRIVE)){
		HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_SET);
	} else HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_RESET);
}

void vcu_interrupt_handler(uint16_t pin){
	switch(pin){
	case START_BUTTON_Pin:
		if((adcBuffer[2] >= 1500) && !(vcuStatus & (1 << VCU_READY_TO_DRIVE))){
			play_rtds = 1;
			vcuStatus |= (1 << VCU_READY_TO_DRIVE);
		}
		break;
	default:
		break;
	}
}
