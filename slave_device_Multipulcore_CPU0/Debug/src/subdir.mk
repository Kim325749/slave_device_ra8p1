################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../src/adc_task_entry_entry.c \
../src/arm_task_entry_entry.c \
../src/chassis_task_entry_entry.c \
../src/hal_warmstart.c \
../src/init_task_entry_entry.c \
../src/uart_rx_task_entry_entry.c \
../src/ws2812_task_entry_entry.c 

C_DEPS += \
./src/adc_task_entry_entry.d \
./src/arm_task_entry_entry.d \
./src/chassis_task_entry_entry.d \
./src/hal_warmstart.d \
./src/init_task_entry_entry.d \
./src/uart_rx_task_entry_entry.d \
./src/ws2812_task_entry_entry.d 

CREF += \
slave_device_Multipulcore_CPU0.cref 

OBJS += \
./src/adc_task_entry_entry.o \
./src/arm_task_entry_entry.o \
./src/chassis_task_entry_entry.o \
./src/hal_warmstart.o \
./src/init_task_entry_entry.o \
./src/uart_rx_task_entry_entry.o \
./src/ws2812_task_entry_entry.o 

MAP += \
slave_device_Multipulcore_CPU0.map 


# Each subdirectory must supply rules for building sources it contributes
src/%.o: ../src/%.c
	@echo 'Building file: $<'
	$(file > $@.in,-mcpu=cortex-m85 -mthumb -mlittle-endian -mfloat-abi=hard -Os -ffunction-sections -fdata-sections -fno-strict-aliasing -fmessage-length=0 -funsigned-char -Wunused -Wuninitialized -Wall -Wextra -Wmissing-declarations -Wconversion -Wpointer-arith -Wshadow -Waggregate-return -Wno-parentheses-equality -Wfloat-equal -g3 -std=c99 -flax-vector-conversions -fshort-enums -fno-unroll-loops -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_gen" -I"." -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg\\bsp" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\aws" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\arm\\CMSIS_6\\CMSIS\\Core\\Include" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\src" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\api" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\instances" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\src\\rm_freertos_port" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\aws\\FreeRTOS\\FreeRTOS\\Source\\include" -D_RENESAS_RA_ -D_RA_CORE=CPU0 -D_RA_ORDINAL=1 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" -x c "$<" -c -o "$@")
	@clang --target=arm-none-eabi @"$@.in"

