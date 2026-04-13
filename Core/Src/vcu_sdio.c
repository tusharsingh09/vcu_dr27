#include <stm32l476xx.h>

#include <main.h>
#include <stdio.h>
#include <string.h>

#include <fatfs.h>

#define BUFF_MAX_WRITING 256

#define FILE_MOUNTED 0
#define FILE_OPEN		1

static FATFS fs;
static FIL fil;
static FRESULT res;
static UINT bytesWritten;

static uint8_t fileStatus;

uint8_t vcu_mount_disk(){
	res = f_mount(&fs, "", 1);
	if(res) printf("Error::Mounting : %d\n", res);
	else printf("Success::Mounted\n");
	fileStatus |= (1 << FILE_MOUNTED);
	return res;
}

void vcu_unmount_disk(){
	f_mount(NULL, "", 1);
	fileStatus &= (0 << FILE_MOUNTED);
}

uint8_t vcu_write_disk(char* buff){
	res = f_open(&fil, "LOG.csv", FA_WRITE | FA_OPEN_APPEND);
	fileStatus |= (1 << FILE_OPEN);
	if(res){
		printf("Error::Opening : %d\n", res);
		return res;
	} else printf("Success::Opened\n");
	res = f_write(&fil, buff, strlen(buff), &bytesWritten);
	f_close(&fil);
	fileStatus &= (0 << FILE_OPEN);
	if(res) printf("Error::Writing : %d\n", res);
	else printf("Success::Written\n");
	return 0;
}

const uint8_t vcu_get_file_status(){
	return fileStatus;
}
