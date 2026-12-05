#include "hardware.h"
#include "app.h"
#include "vcp.h"

int main(void)
{
    SYSTEM_Initialize();
    APP_Init();
    VCP_Init();

    while(1)
    {
        ClrWdt();
        APP_Tasks();
        VCP_Tasks();
    }

    POWER_LowPowerModeEnter(POWER_PDOWN_MODE);

    return 0;
}