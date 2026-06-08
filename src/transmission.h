/*==================================================================================================
 * Project : RTD AUTOSAR 4.9
 * Platform : CORTEXM
 * Peripheral : S32K3XX
 * Dependencies : none
 *
 * Autosar Version : 4.9.0
 * Autosar Revision : ASR_REL_4_9_REV_0000
 * Autosar Conf.Variant :
 * SW Version : 7.0.0
 * Build Version : S32K3_RTD_7_0_0_QLP03_D2512_ASR_REL_4_9_REV_0000_20251210
 *
 * Copyright 2020 - 2026 NXP
 *
 *   NXP Proprietary. This software is owned or controlled by NXP and may only be
 *   used strictly in accordance with the applicable license terms. By expressly
 *   accepting such terms or by downloading, installing, activating and/or otherwise
 *   using the software, you are agreeing that you have read, and that you agree to
 *   comply with and are bound by, such license terms. If you do not agree to be
 *   bound by the applicable license terms, then you may not retain, install,
 *   activate or otherwise use the software.
 ==================================================================================================*/

#ifndef TRANSMISSION_H
#define TRANSMISSION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "Platform_Types.h"

/*==================================================================================================
 *                                      DEFINES
 *==================================================================================================*/

/* Gear limits */
#define MAX_GEAR                        6U
#define MIN_GEAR                        1U
#define NEUTRAL_GEAR                    0U
#define GEAR_CHANGE_THRESHOLD           5U

/* RPM limits */
#define MAX_RPM                         4000U
#define IDLE_RPM                        1900U

/* Speed limits */
#define MAX_SPEED                       215U
#define SPEED_MIN_THRESHOLD             0.001F

/* Acceleration config */
#define ACC_ZERO_COUNTER_THRESHOLD      15U
#define ACCELERATION_MAX_PERCENT        100.0F

/*==================================================================================================
 *                                   FUNCTION PROTOTYPES
 *==================================================================================================*/

/**
 * @brief  Initialize transmission state.
 */
void Transmission_Init(void);

/**
 * @brief  Update vehicle speed based on acceleration and current gear.
 * @param  acceleration  Throttle percentage (0-100).
 */
void Transmission_UpdateSpeed(uint8 acceleration);

/**
 * @brief  Update current gear based on speed and acceleration.
 * @param  accZeroCounter  Number of consecutive zero-acceleration samples.
 */
void Transmission_UpdateGear(uint8 accZeroCounter);

/**
 * @brief  Adjust RPM after a gear shift.
 */
void Transmission_UpdateRPM(void);

/**
 * @brief  Calculate engine RPM based on acceleration and gear.
 * @param  acceleration  Throttle percentage (0-100).
 */
void Transmission_CalculateRPM(uint8 acceleration);

/**
 * @brief  Get the PWM duty cycle to apply to the motor driver (eMIOS).
 *         Mapped to the caller's PWM_PERIOD.
 * @param  pwmPeriod  eMIOS PWM period in counts.
 * @return Duty cycle in counts [0 .. pwmPeriod].
 */
uint16 Transmission_GetMotorDuty(uint16 pwmPeriod);

/**
 * @brief  Get the PCA9685 pulse width for the current gear.
 * @return Pulse value [PCA9685_SERVO_MIN_PULSE .. PCA9685_SERVO_MAX_PULSE].
 */
uint16 Transmission_GetServoPulse(void);

/**
 * @brief  Get current gear (0 = neutral, 1-6 = drive gears).
 */
uint8 Transmission_GetCurrentGear(void);

/**
 * @brief  Get current simulated vehicle speed.
 */
float32 Transmission_GetSpeed(void);

/**
 * @brief  Get current engine RPM.
 */
uint16 Transmission_GetRPM(void);

#ifdef __cplusplus
}
#endif

#endif /* TRANSMISSION_H */
