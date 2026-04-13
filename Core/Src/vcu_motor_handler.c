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

#define APSP1_PWR 3.3
#define APPS2_PWR 1.8

#define BPS_THRESHOLD 1500

extern ADC_HandleTypeDef hadc1;
extern DAC_HandleTypeDef hdac1;

extern uint8_t vcu_mount_disk();
extern uint8_t vcu_write_disk(char* buff);

static uint8_t vcuStatus;
static uint16_t adcBuffer[ADC_BUFFER_LENGTH];

static uint8_t apps1_perc, apps2_perc;
static uint16_t apps_out;

static inline uint8_t apps_in_percent(uint16_t apps, float pwr){
	uint8_t raw = (100.0*(3.3*(float)apps)/(4096.0*pwr));
	return 100*raw/65;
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

	apps1_perc = apps_in_percent(adcBuffer[0], 5);
	apps2_perc = apps_in_percent(adcBuffer[1], 5);

	if(abs(apps1_perc- apps2_perc) > 10) {
		vcuStatus &= ~(1 << VCU_READY_TO_DRIVE);
	}

	if(vcuStatus & (1 << VCU_READY_TO_DRIVE))
		HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_SET);
	else HAL_GPIO_WritePin(IS_READY_TO_DRIVE_GPIO_Port, IS_READY_TO_DRIVE_Pin, GPIO_PIN_RESET);

	apps_out = (vcuStatus & (1 << VCU_READY_TO_DRIVE))?
			((adcBuffer[0] + adcBuffer[1])/2) : 0;

	apps_out *= ((float)apps_in_percent(adcBuffer[3], 5))/100.0;

	HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, apps_out);

	printf("BPS: %d", adcBuffer[2]);
	printf("\tAPP1: %d", apps1_perc);
	printf("\tAPP2: %d", apps2_perc);
	printf("\tPOT: %f", ((float)apps_in_percent(adcBuffer[3], 5))/100.0);
	printf("\t delta: %d", abs(apps1_perc - apps2_perc));
	printf("\tVCU Status: %d", vcuStatus);
	printf("\tAPPS_OUT: %d\n", apps_out);
}

void vcu_interrupt_handler(uint16_t pin){
	switch(pin){
	case START_BUTTON_Pin:
		if(adcBuffer[2] >= 1500) vcuStatus |= (1 << VCU_READY_TO_DRIVE);
		break;
	default:
		break;
	}
}
