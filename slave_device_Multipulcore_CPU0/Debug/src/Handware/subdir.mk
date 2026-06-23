################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../src/Handware/ADC_Reader.c \
../src/Handware/Motor.c \
../src/Handware/PWM.c \
../src/Handware/SG90.c \
../src/Handware/UART_CMD.c \
../src/Handware/WS2812.c 

C_DEPS += \
./src/Handware/ADC_Reader.d \
./src/Handware/Motor.d \
./src/Handware/PWM.d \
./src/Handware/SG90.d \
./src/Handware/UART_CMD.d \
./src/Handware/WS2812.d 

CREF += \
slave_device_Multipulcore_CPU0.cref 

OBJS += \
./src/Handware/ADC_Reader.o \
./src/Handware/Motor.o \
./src/Handware/PWM.o \
./src/Handware/SG90.o \
./src/Handware/UART_CMD.o \
./src/Handware/WS2812.o 

MAP += \
slave_device_Multipulcore_CPU0.map 


# Each subdirectory must supply rules for building sources it contributes
src/Handware/%.o: ../src/Handware/%.c
	@echo 'Building file: $<'
	$(file > $@.in,-mcpu=cortex-m85 -mthumb -mlittle-endian -mfloat-abi=hard -Os -ffunction-sections -fdata-sections -fno-strict-aliasing -fmessage-length=0 -funsigned-char -Wunused -Wuninitialized -Wall -Wextra -Wmissing-declarations -Wconversion -Wpointer-arith -Wshadow -Waggregate-return -Wno-parentheses-equality -Wfloat-equal -g3 -std=c99 -flax-vector-conversions -fshort-enums -fno-unroll-loops -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_gen" -I"." -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg\\bsp" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\fsp_cfg" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra_cfg\\aws" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\arm\\CMSIS_6\\CMSIS\\Core\\Include" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\src" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\api" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\inc\\instances" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\fsp\\src\\rm_freertos_port" -I"D:\\Renesas Project3\\slave_device_Multipulcore_CPU0\\ra\\aws\\FreeRTOS\\FreeRTOS\\Source\\include" -D_RENESAS_RA_ -D_RA_CORE=CPU0 -D_RA_ORDINAL=1 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" -x c "$<" -c -o "$@")
	@clang --target=arm-none-eabi @"$@.in"

