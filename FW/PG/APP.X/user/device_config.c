#include "hardware.h"
#include "device_config.h"
#include "internal_memory_maps.h"
#include "system/soft_rtcc.h"

static device_cfg_t DeviceCfg={
    .PortMode=0
};

void Device_Config_Save(void)
{
    uint8_t *p=(uint8_t *)&DeviceCfg;

    for(int i=0; i<sizeof (device_cfg_t); i++)
    {
        if(EEPROM_Read((eeprom_address_t) (i+EepromMem()->BEGIN_ADDR))!=*p)
        {
            EEPROM_Write((eeprom_address_t) (i+EepromMem()->BEGIN_ADDR), (eeprom_data_t)*p++);
            while(EEPROM_IsBusy());
        }
    }
}

void Device_Config_Load(void)
{
    uint8_t *p=(uint8_t *)&DeviceCfg;

    for(int i=0; i<sizeof (device_cfg_t); i++)
    {
        *p=(uint8_t) EEPROM_Read((eeprom_address_t) (i+EepromMem()->BEGIN_ADDR));
        p++;
    }
}

uint8_t PortMode_Get(void)
{
    if(DeviceCfg.PortMode==0)
        Device_Config_Load();

    return DeviceCfg.PortMode;
}

void PortMode_Set(uint8_t mode)
{
    DeviceCfg.PortMode=mode;
    Device_Config_Save();
}
