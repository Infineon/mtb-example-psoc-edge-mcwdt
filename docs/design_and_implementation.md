[Click here](../README.md) to view the README.

## Design and implementation

The design of this application is minimalistic to get started with code examples on PSOC&trade; Edge MCU devices. All PSOC&trade; Edge E84 MCU applications have a dual-CPU three-project structure to develop code for the CM33 and CM55 cores. The CM33 core has two separate projects for the secure processing environment (SPE) and non-secure processing environment (NSPE). A project folder consists of various subfolders, each denoting a specific aspect of the project. The three project folders are as follows:

**Table 1. Application projects**

Project | Description
--------|------------------------
*proj_cm33_s* | Project for CM33 secure processing environment (SPE)
*proj_cm33_ns* | Project for CM33 non-secure processing environment (NSPE)
*proj_cm55* | CM55 project

<br>

In this code example, at device reset, the secure boot process starts from the ROM boot with the secure enclave (SE) as the root of trust (RoT). From the secure enclave, the boot flow is passed on to the system CPU subsystem where the secure CM33 application starts. After all necessary secure configurations, the flow is passed on to the non-secure CM33 application. Resource initialization for this example is performed by this CM33 non-secure project. It configures the system clocks, pins, clock to peripheral connections, and other platform resources. It then enables the CM55 core using the `Cy_SysEnableCM55()` function and the CM55 core is subsequently put to DeepSleep mode.

The MCWDT has two 16-bit counters (Counter 0 and Counter 1) and one 32-bit counter (Counter 2). In this application, a cascade of Counter 0 and Counter 1 is configured in free-running mode. Counter 0 is clocked by LFCLK; Counter 1 is clocked from Counter 0. The LFCLK source is set to WCO (nominal 32 kHz). The combined counter counts from 0 to 0xFFFFFFFF, which is equivalent to 134217 seconds (~1.5 days). The 32-bit counter (Counter 2) is not used.

The user button (USER BTN 1) is used to mark the start and end points of MCWDT counting. Debounce logic is implemented in firmware to avoid false press events. The counter value is stored for each user button press. The time interval between two button presses is evaluated in seconds and displayed on the UART terminal.

If the initialization of the MCWDT or UART fails, the user LED (USER LED 1) is turned ON.
