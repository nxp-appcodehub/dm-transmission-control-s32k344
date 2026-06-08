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

/**
 * @file    transmission.c
 * @brief   Transmission simulation module.
 * @details Ported from SDK motor.c / servo.c.
 *          All hardware output is decoupled — callers read
 *          Transmission_GetMotorDuty() and Transmission_GetServoPulse()
 *          and drive their respective peripherals.
 */

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
 *                                      INCLUDES
 *==================================================================================================*/
#include "transmission.h"
#include "PCA9685.h"
#include <math.h>

/*==================================================================================================
 *                                      LOCAL MACROS
 *==================================================================================================*/

/* Speed update */
#define MIN_GEAR_FACTOR                 0.2F
#define ACCELERATION_SMOOTHING          0.25F
#define BRAKING_FACTOR                  0.2F
#define BRAKING_DIVISOR                 1.0F
#define BRAKING_THRESHOLD_MULTIPLIER    10U
#define ADD_SPEED_LIMIT_GEAR            2U
#define ADD_SPEED_LIMIT_OFFSET          1U
#define GEAR_FACTOR_STEP                0.1F
#define GEAR_FACTOR_BASE                1.0F

/* RPM calculation */
#define RPM_SMOOTHING_BASE              0.7F
#define RPM_SMOOTHING_LOW               0.3F
#define RPM_SMOOTHING_HIGH              0.85F
#define RPM_SMOOTHING_HIGH_GEAR         0.15F
#define RPM_SMOOTHING_WEIGHT            1.0F

/* RPM shift factors */
#define RPM_SHIFT_UP_BASE               0.6F
#define RPM_SHIFT_STEP                  0.07F
#define RPM_SHIFT_MIN                   0.2F
#define RPM_SHIFT_DOWN_BASE             1.4F
#define RPM_SHIFT_DOWN_MAX              2.0F

/*==================================================================================================
 *                                  LOCAL VARIABLES
 *==================================================================================================*/

/* Speed thresholds per gear (index 0 = neutral threshold) */
static uint8 s_gearSpeed[MAX_GEAR + 1U] =
		{ 3U, 20U, 40U, 70U, 110U, 160U, 200U };

/* Approximate gear ratios (used for shift-up hysteresis) */
static float32 s_gearRatios[MAX_GEAR + 1U] = { 0.0F, 10.0F, 7.0F, 5.0F, 3.0F,
		2.0F, 1.5F };

static float32 s_speed = 0.0F;
static uint16 s_rpm = IDLE_RPM;
static uint8 s_currentGear = NEUTRAL_GEAR;
static uint8 s_previousGear = NEUTRAL_GEAR;

/* Track last committed gear for up/down shift RPM bump */
static uint8 s_lastGear = NEUTRAL_GEAR;
/* Track previous gear direction for braking logic */
static uint8 s_brakingPrevGear = 0U;

/*==================================================================================================
 *                              PRIVATE HELPERS
 *==================================================================================================*/

/**
 * @brief Linear map: value in [0..inMax] → [outMin..outMax], inverted
 *        (higher value → lower output, matching SDK ui16_scaleToDutyCycle).
 */
static uint16 ScaleInverted(uint16 value, uint16 inMax, uint16 outMin,
		uint16 outMax) {
	if (inMax == 0U)
		return outMax;
	if (value >= inMax)
		return outMin;
	return (uint16) (outMax
			- ((uint32) value * (uint32) (outMax - outMin)) / (uint32) inMax);
}

/*==================================================================================================
 *                              PUBLIC FUNCTIONS
 *==================================================================================================*/

void Transmission_Init(void) {
	s_speed = 0.0F;
	s_rpm = IDLE_RPM;
	s_currentGear = NEUTRAL_GEAR;
	s_previousGear = NEUTRAL_GEAR;
	s_lastGear = NEUTRAL_GEAR;
	s_brakingPrevGear = 0U;
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_UpdateSpeed
 *   Mirrors SDK v_updateSpeed().
 *-------------------------------------------------------------------------------------------------*/
void Transmission_UpdateSpeed(uint8 acceleration) {
	uint8 gear = s_currentGear;

	/* Convert 0-100 % to 0.0-1.0 */
	float32 accFactor = (float32) acceleration / ACCELERATION_MAX_PERCENT;

	/* Gear factor: lower gears accelerate faster */
	float32 gearFactor = GEAR_FACTOR_BASE
			- ((float32) (gear - 1U) * GEAR_FACTOR_STEP);
	if (gearFactor < MIN_GEAR_FACTOR) {
		gearFactor = MIN_GEAR_FACTOR;
	}

	accFactor *= gearFactor;

	/* Shift-up hysteresis ceiling */
	float32 shiftUpThreshold = (s_gearRatios[gear]
			+ (float32) GEAR_CHANGE_THRESHOLD) * 1.5F;
	float32 maxPossibleSpeed = (float32) s_gearSpeed[gear] + shiftUpThreshold;

	/* Braking force */
	float32 braking = BRAKING_DIVISOR
			/ ((float32) acceleration + BRAKING_DIVISOR);
	if ((acceleration < (uint8) (gear * (uint8) BRAKING_THRESHOLD_MULTIPLIER))
			&& (s_brakingPrevGear > gear)) {
		braking += BRAKING_DIVISOR - gearFactor;
	}

	/* Acceleration contribution */
	float32 addSpeed = accFactor * (maxPossibleSpeed - s_speed)
			* ACCELERATION_SMOOTHING;
	if ((addSpeed > (float32) gear) && (gear >= ADD_SPEED_LIMIT_GEAR)) {
		addSpeed = (float32) gear - (float32) ADD_SPEED_LIMIT_OFFSET;
	}
	s_speed += addSpeed;

	/* Braking contribution */
	float32 decSpeed = braking * (s_speed * BRAKING_FACTOR);
	s_speed -= decSpeed;

	/* Clamp */
	if (s_speed < SPEED_MIN_THRESHOLD) {
		s_speed = 0.0F;
	}
	if (s_speed > (float32) MAX_SPEED) {
		s_speed = (float32) MAX_SPEED;
	}

	/* Track gear for braking direction logic */
	if (gear != s_lastGear) {
		s_brakingPrevGear =
				(gear == MAX_GEAR) ? (uint8) (MAX_GEAR + 1U) : s_lastGear;
		s_lastGear = gear;
	}
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_UpdateGear
 *   Mirrors SDK v_updateGear().
 *-------------------------------------------------------------------------------------------------*/
void Transmission_UpdateGear(uint8 accZeroCounter) {
	s_previousGear = s_currentGear;

	/* Neutral → 1st */
	if ((s_speed > 0.0F) && (s_currentGear == NEUTRAL_GEAR)
			&& (accZeroCounter == 0U)) {
		s_currentGear++;
	}
	/* 1st → Neutral */
	else if ((s_speed
			<= (float32) (s_gearSpeed[s_currentGear] - GEAR_CHANGE_THRESHOLD))
			&& (s_currentGear == 1U)
			&& (accZeroCounter > ACC_ZERO_COUNTER_THRESHOLD)) {
		s_currentGear--;
	}
	/* Shift up */
	else if ((s_speed
			> (float32) (s_gearSpeed[s_currentGear] + GEAR_CHANGE_THRESHOLD))
			&& (s_currentGear < MAX_GEAR) && (s_currentGear != NEUTRAL_GEAR)) {
		s_currentGear++;
	}
	/* Shift down */
	else if ((s_speed <= (float32) s_gearSpeed[s_currentGear - 1U])
			&& (s_currentGear > MIN_GEAR)) {
		s_currentGear--;
	} else {
		/* No change */
	}
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_UpdateRPM
 *   Mirrors SDK v_updateRPM() — adjusts RPM on gear change.
 *-------------------------------------------------------------------------------------------------*/
void Transmission_UpdateRPM(void) {
	if (s_previousGear == s_currentGear) {
		return;
	}

	float32 rpmChangeFactor;

	if (s_currentGear > s_previousGear) {
		/* Shift up: reduce RPM */
		rpmChangeFactor = RPM_SHIFT_UP_BASE
				- ((float32) (s_currentGear - 1U) * RPM_SHIFT_STEP);
		if (rpmChangeFactor < RPM_SHIFT_MIN) {
			rpmChangeFactor = RPM_SHIFT_MIN;
		}
	} else {
		if (s_currentGear == NEUTRAL_GEAR) {
			rpmChangeFactor = 0.0F;
		} else {
			/* Shift down: raise RPM */
			rpmChangeFactor = RPM_SHIFT_DOWN_BASE
					+ ((float32) (s_currentGear - 1U) * RPM_SHIFT_STEP);
			if (rpmChangeFactor > RPM_SHIFT_DOWN_MAX) {
				rpmChangeFactor = RPM_SHIFT_DOWN_MAX;
			}
		}
	}

	s_rpm = (uint16) ((float32) s_rpm * rpmChangeFactor);

	if ((s_rpm < IDLE_RPM) && (s_currentGear != NEUTRAL_GEAR)) {
		s_rpm = IDLE_RPM;
	}
	if (s_rpm > MAX_RPM) {
		s_rpm = MAX_RPM;
	}
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_CalculateRPM
 *   Mirrors SDK v_calculateRPM().
 *-------------------------------------------------------------------------------------------------*/
void Transmission_CalculateRPM(uint8 acceleration) {
	if (s_currentGear == NEUTRAL_GEAR) {
		return;
	}

	float32 rpmBase = (float32) IDLE_RPM
			+ ((float32) (MAX_RPM - IDLE_RPM)
					* (1.0F - expf(-(float32) acceleration / 20.0F)));

	float32 gearFactor = RPM_SMOOTHING_WEIGHT
			/ (RPM_SMOOTHING_WEIGHT
					+ ((float32) (s_currentGear - 1U) * GEAR_FACTOR_STEP));
	rpmBase *= gearFactor;

	s_rpm = (uint16) (((float32) s_rpm * RPM_SMOOTHING_BASE)
			+ (rpmBase * RPM_SMOOTHING_LOW));

	if (s_currentGear == MAX_GEAR) {
		rpmBase = (float32) MAX_RPM;
		s_rpm = (uint16) (((float32) s_rpm * RPM_SMOOTHING_HIGH)
				+ (rpmBase * RPM_SMOOTHING_HIGH_GEAR));
	}

	if ((s_rpm < IDLE_RPM) && (s_currentGear != NEUTRAL_GEAR)) {
		s_rpm = IDLE_RPM;
	}
	if (s_rpm > MAX_RPM) {
		s_rpm = MAX_RPM;
	}
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_GetMotorDuty
 *   Maps current RPM → eMIOS PWM duty cycle counts.
 *   IDLE_RPM → speedMin (20 % of period), MAX_RPM → pwmPeriod-1.
 *-------------------------------------------------------------------------------------------------*/
uint16 Transmission_GetMotorDuty(uint16 pwmPeriod) {
	uint16 speedMin = (uint16) ((uint32) pwmPeriod * 20U / 100U);
	uint16 speedFull = (uint16) (pwmPeriod - 1U);

	if (s_currentGear == NEUTRAL_GEAR) {
		return 0U;
	}
	if (s_rpm <= IDLE_RPM) {
		return speedMin;
	}
	if (s_rpm >= MAX_RPM) {
		return speedFull;
	}

	uint16 duty = speedMin
			+ (uint16) (((uint32) (s_rpm - IDLE_RPM)
					* (uint32) (speedFull - speedMin))
					/ (uint32) (MAX_RPM - IDLE_RPM));

	return duty;
}

/*--------------------------------------------------------------------------------------------------
 * Transmission_GetServoPulse
 *   Maps current gear → PCA9685 pulse width.
 *   Neutral / gear 0 → MAX_PULSE (same as SDK: neutral = maximum duty).
 *   Gear increases → pulse decreases toward MIN_PULSE.
 *-------------------------------------------------------------------------------------------------*/
uint16 Transmission_GetServoPulse(void) {
	/* Neutral always returns maximum pulse (servo at rest position) */
	if (s_currentGear == NEUTRAL_GEAR) {
		return PCA9685_SERVO_MAX_PULSE;
	}

	/* Linear: gear 1 → just below MAX_PULSE, gear MAX_GEAR → MIN_PULSE */
	return ScaleInverted((uint16) s_currentGear, (uint16) MAX_GEAR,
	PCA9685_SERVO_MIN_PULSE,
	PCA9685_SERVO_MAX_PULSE);
}

/*--------------------------------------------------------------------------------------------------
 * Accessors
 *-------------------------------------------------------------------------------------------------*/
uint8 Transmission_GetCurrentGear(void) {
	return s_currentGear;
}
float32 Transmission_GetSpeed(void) {
	return s_speed;
}
uint16 Transmission_GetRPM(void) {
	return s_rpm;
}

#ifdef __cplusplus
}
#endif
