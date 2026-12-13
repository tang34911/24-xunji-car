/********************************** (C) COPYRIGHT *******************************
 * File Name          : ch32v20x_it.c
 * Author             : WCH (嘻哈队修改: 异常时先断电机)
 * Description        : Main Interrupt Service Routines.
*********************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/
#include "ch32v20x_it.h"
#include "motor.h"

void NMI_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

/*********************************************************************
 * @fn      NMI_Handler
 * @brief   NMI: 先断电机再停住
 */
void NMI_Handler(void)
{
    Motor_HardOff();
    while (1)
    {
    }
}

/*********************************************************************
 * @fn      HardFault_Handler
 * @brief   程序跑飞: 先把电机断掉 (STBY=0), 再复位
 */
void HardFault_Handler(void)
{
    Motor_HardOff();
    NVIC_SystemReset();
    while (1)
    {
    }
}
