#include "hardware.h"
#include "bld.h"
#include "vcp.h"
#include "internal_memory_maps.h"

ISR(BADISR_vect) // VECTOR_DEFAULT
{
    NoInitMem()->Except=MAGIC_EXCEPT_KEY;
    MagicKey_Update();
}

int main(void)
{
    SYSTEM_Initialize();
    BLD_Init();
    VCP_Init();

    while(1)
    {
        ClrWdt();
        BLD_Tasks();
        VCP_Tasks();
    }

    POWER_LowPowerModeEnter(POWER_PDOWN_MODE);

    return 0;
}