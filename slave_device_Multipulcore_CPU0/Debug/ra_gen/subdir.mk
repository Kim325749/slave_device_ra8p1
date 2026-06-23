################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../ra_gen/adc_task_entry.c \
../ra_gen/arm_task_entry.c \
../ra_gen/chassis_task_entry.c \
../ra_gen/common_data.c \
../ra_gen/hal_data.c \
../ra_gen/init_task_entry.c \
../ra_gen/main.c \
../ra_gen/pin_data.c \
../ra_gen/uart_rx_task_entry.c \
../ra_gen/vector_data.c \
../ra_gen/ws2812_task_entry.c 

C_DEPS += \
./ra_gen/adc_task_entry.d \
./ra_gen/arm_task_entry.d \
./ra_gen/chassis_task_entry.d \
./ra_gen/common_data.d \
./ra_gen/hal_data.d \
./ra_gen/init_task_entry.d \
./ra_gen/main.d \
./ra_gen/pin_data.d \
./ra_gen/uart_rx_task_entry.d \
./ra_gen/vector_data.d \
./ra_gen/ws2812_task_entry.d 

CREF += \
slave_device_Multipulcore_CPU0.cref 

OBJS += \
./ra_gen/adc_task_entry.o \
./ra_gen/arm_task_entry.o \
./ra_gen/chassis_task_entry.o \
./ra_gen/common_data.o \
./ra_gen/hal_data.o \
./ra_gen/init_task_entry.o \
./ra_gen/main.o \
./ra_gen/pin_data.o \
./ra_gen/uart_rx_task_entry.o \
./ra_gen/vector_data.o \
./ra_gen/ws2812_task_entry.o 

MAP += \
slave_device_Multipulcore_CPU0.map 


# Each subdirectory must supply rules for building sources it contributes
ra_gen/%.o: ../ra_gen/%.c
	@echo 'Building file: $<'
	$(file > $@.in,-mcpu=cortex-m85 -mthumb -mlittle-endian -mfloat-abi=hard -Os -ffunction-sections -fdata-sections -fno-strict-aliasing -fmessage-length=0 -funsigned-char -Wunused -Wuninitialized -Wall -Wextra -Wmissing-declarations -Wconversion -Wpointer-arith -Wshadow -Waggregate-return -Wno-parentheses-equality -Wfloat-equal -g3 -std=c99 -flax-vector-conversions -fshort-enums -fno-unroll-loops -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_gen" -I"." -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg\\bsp" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\aws" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\arm\\CMSIS_6\\CMSIS\\Core\\Include" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\src" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\api" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\instances" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\src\\rm_freertos_port" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\aws\\FreeRTOS\\FreeRTOS\\Source\\include" -D_RENESAS_RA_ -D_RA_CORE=CPU0 -D_RA_ORDINAL=1 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" -x c "$<" -c -o "$@")
	@clang --target=arm-none-eabi @"$@.in"

