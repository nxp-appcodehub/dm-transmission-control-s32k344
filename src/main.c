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
 * @file    main.c
 * @brief   FRDM-S32K344 Transmission Demo — RTD build.
 * @details Potentiometer → ADC → acceleration (0-100 %) → transmission module
 *          → servo (PCA9685 / I2C) shows gear, motor (eMIOS PWM) reflects RPM.
 */

/*==================================================================================================
 *                                      INCLUDES
 *==================================================================================================*/
#include "Clock_Ip.h"
#include "Siul2_Port_Ip.h"
#include "Siul2_Dio_Ip.h"
#include "Emios_Mcl_Ip.h"
#include "Emios_Pwm_Ip.h"
#include "IntCtrl_Ip.h"
#include "Adc_Sar_Ip.h"
#include "OsIf.h"
#include "Lpi2c_Ip.h"
#include "PCA9685.h"
#include "transmission.h"

/*==================================================================================================
 *                                      DEFINES
 *==================================================================================================*/
#define EMIOS_INSTANCE              1U
#define EMIOS_PWM_CHANNEL           20U
#define PWM_PERIOD                  20000U
#define DUTY_STOP                   0U
#define DUTY_MAX                    PWM_PERIOD          /* 100 % = period counts (comfort-project convention) */
#define SPEED_MIN                   (PWM_PERIOD * 20U / 100U)   /* 4000 — 20 % dead-band */

/* ADC */
#define ADC_INSTANCE                ADCHWUNIT_0_INSTANCE
#define ADC_CHANNEL                 7U
#define ADC_RESOLUTION              (1U << 14)  /* 14-bit */

/* Servo */
#define SERVO_CHANNEL               0U

/* Loop timing */
#define MAIN_LOOP_DELAY_MS          50U         /* 20 Hz update rate */
#define ADC_ZERO_THRESHOLD          1U

/* DWT cycle counter (Cortex-M7) */
#define DWT_LAR                     (*(volatile uint32 *)0xE0001FB0UL)
#define DWT_CTRL                    (*(volatile uint32 *)0xE0001000UL)
#define DWT_CYCCNT                  (*(volatile uint32 *)0xE0001004UL)
#define CM7_DEMCR                   (*(volatile uint32 *)0xE000EDFCUL)
#define DWT_LAR_UNLOCK_KEY          0xC5ACCE55UL
#define DEMCR_TRCENA_BIT            (1UL << 24)
#define DWT_CYCCNTENA_BIT           (1UL << 0)
#define CORE_CLOCK_HZ               160000000UL
#define CYCLES_PER_MS               (CORE_CLOCK_HZ / 1000U)

/*==================================================================================================
 *                                      TYPES
 *==================================================================================================*/
typedef enum {
	MOTOR_COAST = 0U, MOTOR_FORWARD = 1U, MOTOR_REVERSE = 2U, MOTOR_BRAKE = 3U
} Motor_StateType;

/*==================================================================================================
 *                                  LOCAL VARIABLES
 *==================================================================================================*/
static volatile boolean s_adcDone = FALSE;
static volatile uint16 s_adcRaw = 0U;
static uint16 s_adcMaxSeen = (uint16) ADC_RESOLUTION;

/*==================================================================================================
 *                               EXTERNAL FUNCTIONS
 *==================================================================================================*/
extern void Adc_Sar_0_Isr(void);
/*==================================================================================================
 *                              PRIVATE FUNCTION PROTOTYPES
 *==================================================================================================*/
static uint16 ReadAdc(void);
static uint8 AdcToAcceleration(uint16 adcValue, uint16 adcMax);
static void Motor_Enable(void);
static void Motor_SetState(Motor_StateType state);
static void Motor_SetSpeed(uint16 dutyCycle);
static uint16 AccelToMotorDuty(uint8 acceleration);
void DelayMs(uint32 ms);

/*==================================================================================================
 *                                      MAIN
 *==================================================================================================*/
int main(void) {
	uint8 acceleration = 0U;
	uint8 accZeroCounter = 0U;

	/*--------------------------------------------------------------------------
	 * Hardware Initialisation
	 *------------------------------------------------------------------------*/
	Clock_Ip_Init(&Clock_Ip_aClockConfig[0]);
	OsIf_Init(NULL_PTR);

	Siul2_Port_Ip_Init(
	NUM_OF_CONFIGURED_PINS_PortContainer_0_BOARD_InitPeripherals,
			g_pin_mux_InitConfigArr_PortContainer_0_BOARD_InitPeripherals);

	/* eMIOS for motor PWM */
	Emios_Mcl_Ip_Init(EMIOS_INSTANCE, &Emios_Mcl_Ip_Sa_1_Config);
	Emios_Pwm_Ip_InitChannel(EMIOS_INSTANCE, &Emios_Pwm_Ip_Sa_I1_Ch20);

	/* I2C for PCA9685 servo controller */
	Lpi2c_Ip_MasterInit(PCA9685_I2C_INSTANCE,
			&I2c_Lpi2cMaster_HwChannel1_Channel0);

	/* ADC */
	Adc_Sar_Ip_Init(ADC_INSTANCE, &AdcHwUnit_0);
	IntCtrl_Ip_InstallHandler(ADC0_IRQn, Adc_Sar_0_Isr, NULL_PTR);
	IntCtrl_Ip_EnableIrq(ADC0_IRQn);

	for (uint8 i = 0U; i < 6U; i++) {
		Adc_Sar_Ip_DoCalibration(ADC_INSTANCE);
	}
	Adc_Sar_Ip_EnableNotifications(ADC_INSTANCE,
	ADC_SAR_IP_NOTIF_FLAG_NORMAL_ENDCHAIN);

	/*--------------------------------------------------------------------------
	 * PCA9685 Init — halt on I2C fault
	 *------------------------------------------------------------------------*/
	if (PCA9685_Init() != LPI2C_IP_SUCCESS_STATUS) {
		while (1) {
			DelayMs(100U);
		}
	}

	/*--------------------------------------------------------------------------
	 * Motor Setup
	 *------------------------------------------------------------------------*/
	Motor_Enable();
	Motor_SetState(MOTOR_FORWARD);
	Motor_SetSpeed(DUTY_STOP);

	/*--------------------------------------------------------------------------
	 * Servo Self-Test
	 *------------------------------------------------------------------------*/
	for (uint8 gear = 0U; gear <= (uint8) MAX_GEAR; gear++) {
		uint16 pulse =
				(gear == (uint8) NEUTRAL_GEAR) ?
						PCA9685_SERVO_MAX_PULSE :
						(uint16) (PCA9685_SERVO_MAX_PULSE
								- ((uint32) gear
										* (uint32) (PCA9685_SERVO_MAX_PULSE
												- PCA9685_SERVO_MIN_PULSE))
										/ (uint32) MAX_GEAR);
		(void) PCA9685_SetPWM(SERVO_CHANNEL, 0U, pulse);
		DelayMs(300U);
	}
	(void) PCA9685_SetPWM(SERVO_CHANNEL, 0U, PCA9685_SERVO_MAX_PULSE);
	DelayMs(300U);

	/*--------------------------------------------------------------------------
	 * Transmission Init
	 *------------------------------------------------------------------------*/
	Transmission_Init();

	/*--------------------------------------------------------------------------
	 * Main Loop  (~20 Hz)
	 *------------------------------------------------------------------------*/
	while (1) {
		/*--- 1. Read potentiometer → acceleration percentage ---*/
		uint16 adcValue = ReadAdc();

		if (adcValue > s_adcMaxSeen) {
			s_adcMaxSeen = adcValue;
		}

		acceleration = AdcToAcceleration(adcValue, s_adcMaxSeen);

		if (acceleration < ADC_ZERO_THRESHOLD) {
			if (accZeroCounter < 255U) {
				accZeroCounter++;
			}
		} else {
			accZeroCounter = 0U;
		}

		/*--- 2. Run transmission model (gear selection + RPM for servo) ---*/
		Transmission_UpdateSpeed(acceleration);
		Transmission_UpdateGear(accZeroCounter);
		Transmission_UpdateRPM();
		Transmission_CalculateRPM(acceleration);

		/*--- 3. Drive servo to display current gear ---*/
		(void) PCA9685_SetPWM(SERVO_CHANNEL, 0U, Transmission_GetServoPulse());

		/*--- 4. Drive motor — direct pot → duty mapping ---
		 *
		 *  The transmission RPM model is intentionally NOT used for motor duty.
		 *  Routing through RPM introduces smoothing lag that prevents the motor
		 *  from reaching full speed with a period of 20000 counts.
		 *  Instead, acceleration maps linearly to [SPEED_MIN .. DUTY_MAX]
		 *  so pot-min → stopped, pot-max → 100 % duty (matches comfort demo).
		 *---------------------------------------------------------------*/
		Motor_SetSpeed(AccelToMotorDuty(acceleration));

		/*--- 5. Wait ---*/
		DelayMs(MAIN_LOOP_DELAY_MS);
	}

	return 0;
}

/*==================================================================================================
 *                              PRIVATE FUNCTIONS
 *==================================================================================================*/

/**
 * @brief Blocking delay using OsIf system counter.
 * @param ms  Number of milliseconds to wait.
 *            Must not exceed 4,294,967 ms to avoid uint32 overflow in ms * 1000U.
 */
void DelayMs(uint32 ms) {
	uint32 cur = OsIf_GetCounter(OSIF_COUNTER_SYSTEM);
	uint32 elapsed = 0U;
	uint32 timeout = OsIf_MicrosToTicks(ms * 1000U, OSIF_COUNTER_SYSTEM);

	while (elapsed < timeout) {
		elapsed += OsIf_GetElapsed(&cur, OSIF_COUNTER_SYSTEM);
	}
}

/**
 * @brief Trigger one ADC conversion and wait for callback result.
 */
static uint16 ReadAdc(void) {
	s_adcDone = FALSE;
	Adc_Sar_Ip_StartConversion(ADC_INSTANCE, ADC_SAR_IP_CONV_CHAIN_NORMAL);
	while (!s_adcDone) { /* wait for ISR */
	}
	return s_adcRaw;
}

/**
 * @brief Map ADC reading to 0-100 % acceleration.
 */
static uint8 AdcToAcceleration(uint16 adcValue, uint16 adcMax) {
	if (adcMax == 0U) {
		return 0U;
	}
	if (adcValue >= adcMax) {
		return 100U;
	}
	return (uint8) (((uint32) adcValue * 100U) / (uint32) adcMax);
}

static void Motor_Enable(void) {
	Siul2_Dio_Ip_WritePin(SLP_PORT, SLP_PIN, 1U);
}

static void Motor_SetState(Motor_StateType state) {
	switch (state) {
	case MOTOR_FORWARD:
		Siul2_Dio_Ip_WritePin(IN1_PORT, IN1_PIN, 1U);
		Siul2_Dio_Ip_WritePin(IN2_PORT, IN2_PIN, 0U);
		break;
	case MOTOR_REVERSE:
		Siul2_Dio_Ip_WritePin(IN1_PORT, IN1_PIN, 0U);
		Siul2_Dio_Ip_WritePin(IN2_PORT, IN2_PIN, 1U);
		break;
	case MOTOR_BRAKE:
		Siul2_Dio_Ip_WritePin(IN1_PORT, IN1_PIN, 1U);
		Siul2_Dio_Ip_WritePin(IN2_PORT, IN2_PIN, 1U);
		break;
	case MOTOR_COAST:
	default:
		Siul2_Dio_Ip_WritePin(IN1_PORT, IN1_PIN, 0U);
		Siul2_Dio_Ip_WritePin(IN2_PORT, IN2_PIN, 0U);
		break;
	}
}

/**
 * @brief Write a duty-cycle count to the eMIOS PWM channel.
 *        Enforces: 0 → stopped, else clamped to [SPEED_MIN .. DUTY_MAX].
 *        Mirrors Motor_ApplyStep() pattern from the comfort demo.
 */
static void Motor_SetSpeed(uint16 dutyCycle) {
	if (dutyCycle == DUTY_STOP) {
		(void) Emios_Pwm_Ip_SetDutyCycle(EMIOS_INSTANCE, EMIOS_PWM_CHANNEL,
		DUTY_STOP);
		return;
	}

	if (dutyCycle < (uint16) SPEED_MIN) {
		dutyCycle = (uint16) SPEED_MIN;
	}
	if (dutyCycle > (uint16) DUTY_MAX) {
		dutyCycle = (uint16) DUTY_MAX;
	}

	(void) Emios_Pwm_Ip_SetDutyCycle(EMIOS_INSTANCE, EMIOS_PWM_CHANNEL,
			dutyCycle);
}

/**
 * @brief Convert 0-100 % acceleration directly to PWM duty counts.
 *
 *  acceleration == 0  →  DUTY_STOP  (0 counts)
 *  acceleration == 1  →  SPEED_MIN  (4000 counts, 20 %)
 *  acceleration == 100 → DUTY_MAX   (20000 counts, 100 %)
 *
 *  This bypasses the RPM model so the potentiometer always spans
 *  the full physical speed range of the TB6593FNG / motor.
 *  The transmission RPM state is still maintained for the servo display.
 */
static uint16 AccelToMotorDuty(uint8 acceleration) {
	if (acceleration == 0U) {
		return DUTY_STOP;
	}

	/* Linear map: 1 % → SPEED_MIN, 100 % → DUTY_MAX */
	uint32 duty = (uint32) SPEED_MIN
			+ (((uint32) (acceleration - 1U) * (uint32) (DUTY_MAX - SPEED_MIN))
					/ 99U);

	if (duty > (uint32) DUTY_MAX) {
		duty = (uint32) DUTY_MAX;
	}

	return (uint16) duty;
}

/**
 * @brief   ADC end-of-chain notification callback.
 * @details Called by the ADC SAR driver ISR when the normal conversion chain
 *          completes. Reads the result from channel ADC_CHANNEL into s_adcRaw
 *          and sets s_adcDone so ReadAdc() can exit its wait loop.
 */
void AdcEndOfChainNotif(void) {
	s_adcRaw = Adc_Sar_Ip_GetConvData(ADC_INSTANCE, ADC_CHANNEL);
	s_adcDone = TRUE;
}
