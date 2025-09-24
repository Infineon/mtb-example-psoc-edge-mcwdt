/*******************************************************************************
* File Name:   main.c

* Description: This source file contains the main routine for non-secure
*              application demonstrating Multi-Counter Watchdog
*              Timer (MCWDT) on CM33 CPU.
*
* Related Document: See README.md
*
*
********************************************************************************
* Copyright 2023-2025, Cypress Semiconductor Corporation (an Infineon company) or
* an affiliate of Cypress Semiconductor Corporation.  All rights reserved.
*
* This software, including source code, documentation and related
* materials ("Software") is owned by Cypress Semiconductor Corporation
* or one of its affiliates ("Cypress") and is protected by and subject to
* worldwide patent protection (United States and foreign),
* United States copyright laws and international treaty provisions.
* Therefore, you may use this Software only as provided in the license
* agreement accompanying the software package from which you
* obtained this Software ("EULA").
* If no EULA applies, Cypress hereby grants you a personal, non-exclusive,
* non-transferable license to copy, modify, and compile the Software
* source code solely for use in connection with Cypress's
* integrated circuit products.  Any reproduction, modification, translation,
* compilation, or representation of this Software except as specified
* above is prohibited without the express written permission of Cypress.
*
* Disclaimer: THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND,
* EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, NONINFRINGEMENT, IMPLIED
* WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE. Cypress
* reserves the right to make changes to the Software without notice. Cypress
* does not assume any liability arising out of the application or use of the
* Software or any product or circuit described in the Software. Cypress does
* not authorize its products for use in any products where a malfunction or
* failure of the Cypress product may reasonably be expected to result in
* significant property damage, injury or death ("High Risk Product"). By
* including Cypress's product in a High Risk Product, the manufacturer
* of such system or application assumes all risk of such use and in doing
* so agrees to indemnify Cypress against all liability.
*******************************************************************************/
#include "retarget_io_init.h"


/*******************************************************************************
* Macros
********************************************************************************/
#define MCWDT_HW                            (CYBSP_CM33_LPTIMER_0_HW)
#define MCWDT_COUNTER0_MATCH_VAL            (65535U)
#define MCWDT_COUNTER1_MATCH_VAL            (65535U)
#define MCWDT_COUNTER0_LOWER_LIMIT          (0U)
#define MCWDT_COUNTER1_LOWER_LIMIT          (0U)
#define MCWDT_COUNTER2_TOGGLE_BIT           (0U)
#define RESET_VAL                           (0U)                    

/* Switch press/release check interval in milliseconds for debouncing */
#define SWITCH_DEBOUNCE_CHECK_UNIT          (1U)

/* Number of debounce check units to count before considering that switch is pressed
 * or released */
#define SWITCH_DEBOUNCE_MAX_PERIOD_UNITS    (80U)

/* The function Cy_MCWDT_Enable() waits for some delay in microseconds before
 * returning */
#define MCWDT_0_ENABLE_DELAY                (93U)

/* Value to switch LED ON  */
#define LED_ON                              (0U)

#define BUTTON_RELEASED                     (0U)

#define BUTTON_PRESSED                      (1U)

/* The timeout value in microsecond used to wait for core to be booted */
#define CM55_BOOT_WAIT_TIME_USEC            (10U)

/* App boot address for CM55 project */
#define CM55_APP_BOOT_ADDR          (CYMEM_CM33_0_m55_nvm_START + \
                                        CYBSP_MCUBOOT_HEADER_SIZE)

/*******************************************************************************
* Global Variables
*******************************************************************************/
/* MCWDT configuration */
const cy_stc_mcwdt_config_t mcwdt_config =
{
    .c0Match = MCWDT_COUNTER0_MATCH_VAL,
    .c1Match = MCWDT_COUNTER1_MATCH_VAL,
    .c0Mode = CY_MCWDT_MODE_INT,
    .c1Mode = CY_MCWDT_MODE_INT,
    .c2ToggleBit = MCWDT_COUNTER2_TOGGLE_BIT,
    .c2Mode = CY_MCWDT_MODE_NONE,
    .c0ClearOnMatch = false,
    .c1ClearOnMatch = false,
    .c0c1Cascade = true,
    .c1c2Cascade = false,
    .c0LowerLimitMode = CY_MCWDT_LOWER_LIMIT_MODE_NOTHING,
    .c0LowerLimit = MCWDT_COUNTER0_LOWER_LIMIT,
    .c1LowerLimitMode = CY_MCWDT_LOWER_LIMIT_MODE_NOTHING,
    .c1LowerLimit = MCWDT_COUNTER1_LOWER_LIMIT,
};


/*******************************************************************************
* Function Name: read_user_button_status
********************************************************************************
* Summary:
*  Reads and returns the current status of the switch.
*
* Parameters:
*  None
*
* Return:
*  Returns non-zero value if switch is pressed and zero otherwise.
*
*******************************************************************************/
uint32_t read_user_button_status(void)
{
    uint32_t delayCounter = 0;
    uint32_t sw_status = 0;

    /* Check if the switch is pressed */
    while (BUTTON_RELEASED == Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_NUM))
    {
        /* Switch is pressed. Proceed for debouncing. */
        Cy_SysLib_Delay(SWITCH_DEBOUNCE_CHECK_UNIT);
        ++delayCounter;

        /* Keep checking the switch status till the switch is pressed for a minimum
         * period of SWITCH_DEBOUNCE_CHECK_UNIT x SWITCH_DEBOUNCE_MAX_PERIOD_UNITS
         */
        if (delayCounter > SWITCH_DEBOUNCE_MAX_PERIOD_UNITS)
        {
            /* Wait till the switch is released */
            while(BUTTON_RELEASED == Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_NUM))
            {
            }

            /* Debounce when the switch is being released */
            do
            {
                delayCounter = 0;

                while(SWITCH_DEBOUNCE_MAX_PERIOD_UNITS > delayCounter)
                {
                    Cy_SysLib_Delay(SWITCH_DEBOUNCE_CHECK_UNIT);
                    ++delayCounter;
                }

            } while(BUTTON_RELEASED == Cy_GPIO_Read(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_NUM));

            /* Switch is pressed and released*/
            sw_status = BUTTON_PRESSED;
        }
    }

    return (sw_status);
}


/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
*  This is the main function for non-secure CM33 CPU application. 
*  This application uses cascaded Counter 0 and Counter 1 from MCWDT block.
*  The main loop waits till the user button is pressed.  
*  Once pressed, it measures the time interval between button presses using the timer
*  and publish the measured time over UART.
*
* Parameters:
*  none
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;
    cy_en_mcwdt_status_t mcwdt_init_status = CY_MCWDT_SUCCESS;

    /* Switch press event count value */
    uint32_t event1_cnt, event2_cnt;
    uint32_t counter1_value, counter0_value;

    /* The time between two presses of switch */
    uint32_t timegap;

    /* Initialize the device and board peripherals */
    result = cybsp_init();

    /* BSP initialization failed. Stop program execution */
    if (CY_RSLT_SUCCESS != result)
    {
        CY_ASSERT(0);
    }

    /* Enable global interrupts */
    __enable_irq();

    /* Initialize retarget-io to use the debug UART port */
    init_retarget_io();
    
    /* Initialize the MCWDT_0 */
    mcwdt_init_status = Cy_MCWDT_Init(MCWDT_HW, &mcwdt_config);

    if(CY_MCWDT_SUCCESS != mcwdt_init_status)
    {
        handle_app_error();
    }

    /* Enable the MCWDT_0 counters */
    Cy_MCWDT_Enable(MCWDT_HW, CY_MCWDT_CTR0|CY_MCWDT_CTR1,
                    MCWDT_0_ENABLE_DELAY);

    /* Initialize event count value */
    event1_cnt = RESET_VAL;
    event2_cnt = RESET_VAL;

    /* Print a message on UART */
    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
    printf("\x1b[2J\x1b[;H");

    printf("*************** "
            "PSOC Edge MCU: Multi-Counter Watchdog Timer Example "
            "*************** \r\n\n");

    printf("\r\nMCWDT initialization is complete. Press the user button to "
           "display the time between two presses of the user button. \r\n");

    /* Enable CM55. */
    /* CM55_APP_BOOT_ADDR must be updated if CM55 memory layout is changed.*/
    Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);

    for(;;)
    {
        /* Check if the switch is pressed.
         * Note that if the switch is pressed, the CPU will not return from
         * read_user_button_status() function until the switch is released.
         */
        if (BUTTON_RELEASED != read_user_button_status())
        {
            /* Consider previous key press as 1st key press event */
            event1_cnt = event2_cnt;

            /* Consider current key press as 2nd key press event and get live
             * counter value from MCWDT_0.
             * Note that MCWDT_0 Counter1 is cascaded from MCWDT_0 Counter0
             */
            counter0_value = Cy_MCWDT_GetCount(MCWDT_HW, CY_MCWDT_COUNTER0);
            counter1_value = Cy_MCWDT_GetCount(MCWDT_HW, CY_MCWDT_COUNTER1);
            event2_cnt = ((counter1_value<<16) | (counter0_value<<0));

            /* Calculate the time between two presses of switch and print on the
             * terminal. MCWDT Counter0 and Counter1 are clocked by LFClk sourced
             * from WCO of frequency 32768 Hz
             */
            if(event2_cnt > event1_cnt)
            {
                timegap = (event2_cnt - event1_cnt)/CY_SYSCLK_WCO_FREQ;
                /* Print the timegap value */
                printf("\r\nThe time between two presses of user button = %ds\r\n",
                       (unsigned int)timegap);
            }
            else /* counter overflow */
            {
                /* Print a message on overflow of counter */
                printf("\r\n\r\nCounter overflow detected\r\n");
            }
        }
    }
}

/* [] END OF FILE */