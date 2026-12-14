#include "hardware.h"
#include "vcp.h"
#include "app_icsp.h"
#include "app_uart.h"
#include "volt_monitor.h"

ISR(BADISR_vect) // VECTOR_DEFAULT
{
    ;
}

void VCP_PortOpenedCallback(void)
{

}

void VCP_PortClosedCallback(void)
{

}

int main(void)
{
    SYSTEM_Initialize();
    Tick_Timer_Init(NULL);
    VCP_Init();
    VOLT_MONI_Init();
    APP_ICSP_Init();
    APP_UART_Init();

    while(1)
    {
        ClrWdt();
        VCP_Tasks();
        VOLT_MONI_Tasks();
        APP_ICSP_Tasks();
    }

    POWER_LowPowerModeEnter(POWER_PDOWN_MODE);

    return 0;
}