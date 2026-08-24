# NXP Application Code Hub
[<img src="https://mcuxpresso.nxp.com/static/icon/nxp-logo-color.svg" width="100"/>](https://www.nxp.com)

## Transmission Control Module On FRDM-A-S32K344
This demo showcases the simulation of an automotive transmission system using embedded peripherals. It reads throttle input from a potentiometer feeds it into a transmission model that computes vehicle speed, gear selection, and engine RPM across six forward gears and neutral. The current gear is displayed in real time by positioning a servo motor, while a DC motor reflects throttle input through variable PWM duty cycle on an eMIOS channel. The example illustrates how automotive drivetrain principles — including gear shift hysteresis, RPM smoothing, and torque-based acceleration modelling — are applied to embedded motor control, emphasising the integration of analogue sensing, I2C communication, and PWM generation to represent the behaviour of a real vehicle transmission system.
[<br><img src="images/demo.png" width="400"/>](./images/demo.png)

#### Boards: FRDM-A-S32K344
#### Categories: Sensor, Motor Control
#### Peripherals: GPIO, eMIOS, ADC, I2C
#### Toolchains: S32 Design Studio IDE

## Table of Contents
1. [Software and Tools](#step1)
2. [Hardware](#step2)
3. [Setup](#step3)
4. [Results](#step4)
5. [Support](#step5)
6. [Release Notes](#step6)

## 1. Software and Tools<a name="step1"></a>
This example was developed using the FRDM Automotive Bundle for S32K3 + S32M27. To download and install the complete software and tools ecosystem, use the following link:
- [ FRDM Automotive S32K3 + S32M27 Board Installation Package](https://www.nxp.com/app-autopackagemgr/automotive-software-package-manager:AUTO-SW-PACKAGE-MANAGER?currentTab=0&selectedDevices=S32K3&applicationVersionID=203)

## 2. Hardware<a name="step2"></a>
### 2.1 Required Hardware
- Personal Computer
- Type-C USB cable
  
| Boards | Images |
| ----------- | ------- |
| - [FRDM-A-S32K344](https://www.nxp.com/design/design-center/development-boards-and-designs/S32K344MINI-EVB) | <img src="images/S32K344MINI-EVB.png" width="400"> |
| - [FRDM K64 click shield](https://www.mikroe.com/frdm-k64-click-shield) | <p align="center"><img src="images/frdm-k64-click.jpg" width="400"/> |
| - [Servo Click](https://www.mikroe.com/servo-click) <br> - [Micro Servo motor SG 180 degree](https://www.mikroe.com/micro-servo-motor-sg-180-degree) | <p align="center"><img src="images/servo-click.jpg" height="300"/>  <img src="images/micro-servo-motor-sg-180-degree.jpg" height="300"/> |
| - [DC Motor 2 Click](https://www.mikroe.com/dc-motor-2-click)<br>- [DC Motor](https://www.mikroe.com/dc-gear-motor) | <p align="center"><img src="images/dc-motor2-click.jpg" height="300"/> <img src="images/dc-gear-motor.png" height="300"/></p> |

### 2.2 Hardware Connections
| FRDM-A-S32K344   | Header Pin |I/O| FRDM Shield  | Click Board   | Click Pin | Description  |
|------------------|------------|---|--------------|---------------|-----------|--------------|
| PTB17 GPIO, 49   | J2 pin 5   | → | D10          | Servo Click   | OE        | Output Enable|
| PTC6 LPI2C1_SDA  | J2 pin 17  | → | SDA          | Servo Click   | SDA       | I2C SDA Pin  |
| PTC7 LPI2C1_SCL  | J2 pin 19  | → | SCL          | Servo Click   | SCL       | I2C SCL Pin  |
| P5V0 power 5V    | JA3 pin 11 | → | 5V power     | Servo Click   | 5V        | VCC MOT move 0ohm to 5V |
| PTA13 GPIO       | J4 pin 5   | → | A2           | DC MOTOR 2    | IN2       | Data input 2       |
| PTC10 GPIO       | J2 pin 3  | → | D9           | DC MOTOR 2    | IN1       | Data input 1       |
| PTD3 GPIO        | JA1 pin 7 | → | D3           | DC MOTOR 2    | SLP       | Sleep control      |
| PTA3 EMIOS       | JP1 pin 11  | → | D5           | DC MOTOR 2    | PWM       | PWM control        |
| GND              | JA3 pin 13 | → | GND          | DC MOTOR 2    | GND       | Ground             |
| VDD_PERH         | JA3 pin 7  | → | 3.3V         | DC MOTOR 2    | 3V3       | Power Supply       |

- Connect the 3.4V DC Power Supply to the MikroE Clicks, in order to power the Motors:
  - DC Motor 2 Click:
    - GND -> PGND
    - 3.4V -> VM
    - Motor+ -> Out2
    - Motor- -> Out1

**Note:** The Servo Click motor can be powered in two ways:

- **External Power (default)**: Connect an external 5V power supply to the Servo Click's VCC MOT terminal — no hardware modification is needed.
- **Board Power**: Move the VCC MOT 0Ω resistor from the EXT position to the 5V position on the Servo Click board. This allows the servo motor to be powered directly from the FRDM-A-S32K344 board's 5V rail, eliminating the need for an external power supply.

The Servo motor is connected to the Servo Click on the channel 1, folowing table:

| Servo Click | Servo Motor |
|-------------|-------------|
| GND         | Brown Wire  |
| VCC         | Red Wire    |
| PWM         | Orange Wire |

### 2.3 Debugger Connection
- Connect the Type-C USB cable to PC and FRDM-A-S32K344 board for power supply and debugging

## 3. Setup<a name="step3"></a>

### 3.1 Import the Project into S32 Design Studio IDE
1. Open S32 Design Studio IDE, in the Dashboard Panel, choose **Import project from Application Code Hub**.
[<p align="center"><img src="images/import_project_1.png" width="400"/></p>](./images/import_project_1.png)

2. You can find the demo you need by searching for the name directly. Open the project, click the **GitHub link** from this window, S32 Design Studio IDE will automatically retrieve project attributes then click **Next>**.
[<p align="center"><img src="images/import_project_3.png" width="600"/></p>](./images/import_project_3.png)

3. Select **main** branch and then click **Next>**.
4. Select your local path for the repo in **Destination->Directory** window. The S32 Design Studio IDE will clone the repo into this path, click **Next>**.

5. Select **Import existing Eclipse projects** then click **Next>**.

6. Select the project in this repo (only one project in this repo) then click **Finish**.
### 3.2 Generating, Building and Running the Example
1. In Project Explorer, right-click the project and select **Update Code and Build Project**. This will generate the configuration (Pins, Clocks, Peripherals), update the source code and build the project using the active configuration (e.g. Debug_FLASH).
Make sure the build completes successfully and the *.elf file is generated without errors.
[<p align="center"><img src="images/update_and_build.png" width="200"/></p>](./images/update_and_build.png)
Press **Yes** in the **SDK Component Management** pop-up window to continue.

2. Go to **Debug** and select **Debug Configurations**. There will be a debug configuration for this project:
[<p align="center"><img src="images/Debug_config.png" width="200"/></p>](./images/Debug_config.png)

        Configuration Name                  Description
        -------------------------------     -----------------------
        $(example)_debug_flash_pemicro      Debug the FLASH configuration using PEmicro probe

    Select the desired debug configuration and click on **Debug**. Now the perspective will change to the **Debug Perspective**.
    Use the controls to control the program flow.

## 4. Results<a name="step4"></a>
The demo brings together a potentiometer, a DC motor, and a servo into a live automatic transmission simulation:

- Potentiometer → Acceleration: Rotating the potentiometer is read by the ADC and instantly converted to an acceleration demand (0–100 %).
- Automatic Gear Selection: The transmission model evaluates the acceleration demand and selects the appropriate gear, driving the PCA9685 servo to physically point to the current gear on a graduated scale.
- Motor Speed Control: The DC motor (TB6593FNG H-bridge) tracks the potentiometer directly via eMIOS PWM — from a 20 % dead-band minimum up to full speed — so the user always commands the complete physical speed range.
- Idle Downshift: When the potentiometer is held at zero, the transmission detects sustained idle and automatically downshifts back toward neutral.
- Consistent 20 Hz Loop: All inputs, calculations, and actuator updates run at a fixed 20 Hz rate, keeping the motor and servo in sync at all times
[<p align="center"><img src="images/result.gif" width=400/></p>](./images/result.gif)

## 5. Support<a name="step5"></a>
For general technical questions related to NXP microcontrollers, please use the *NXP Community Forum*.
#### Project Metadata

<!----- Boards ----->
[![Board badge](https://img.shields.io/badge/Board-FRDM&ndash;A&ndash;S32K344-blue)]()

<!----- Categories ----->
[![Category badge](https://img.shields.io/badge/Category-SENSOR-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=sensor)
[![Category badge](https://img.shields.io/badge/Category-MOTOR_CONTROL-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=motor_control)

<!----- Peripherals ----->
[![Peripheral badge](https://img.shields.io/badge/Peripheral-GPIO-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=gpio)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-eMIOS-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=emios)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-ADC-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=adc)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-I2C-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=i2c)

<!----- Toolchains ----->
[![Toolchain badge](https://img.shields.io/badge/Toolchain-S32%20DESIGN%20STUDIO%20IDE-orange)](https://mcuxpresso.nxp.com/appcodehub?toolchain=s32_design_studio_ide)

Questions regarding the content/correctness of this example can be entered as Issues within this GitHub repository.

>**Warning**: For more general technical questions regarding NXP Microcontrollers and the difference in expected functionality, enter your questions on the [NXP Community Forum](https://community.nxp.com/)

[![Follow us on Youtube](https://img.shields.io/badge/Youtube-Follow%20us%20on%20Youtube-red.svg)](https://www.youtube.com/NXP_Semiconductors)
[![Follow us on LinkedIn](https://img.shields.io/badge/LinkedIn-Follow%20us%20on%20LinkedIn-blue.svg)](https://www.linkedin.com/company/nxp-semiconductors)
[![Follow us on Facebook](https://img.shields.io/badge/Facebook-Follow%20us%20on%20Facebook-blue.svg)](https://www.facebook.com/nxpsemi/)
[![Follow us on Twitter](https://img.shields.io/badge/X-Follow%20us%20on%20X-black.svg)](https://x.com/NXP)

## 6. Release Notes<a name="step6"></a>
| Version | Description / Update                           | Date                        |
|:-------:|------------------------------------------------|----------------------------:|
| 1.0     | Initial release on Application Code Hub        | June 8<sup>th</sup> 2026     |
| 1.1     | Updated to FRDM Automotive S32K3 + S32M27 (RTD 7.0.1)        |August 24<sup>th</sup> 2026|