#ifndef DEVICE_CONFIG_H
#define	DEVICE_CONFIG_H

#include "common/libdef.h"
#include "project_cfg.h"

typedef struct
{
    uint8_t PortMode;
    uint8_t Rfu;
} __attribute_packed__ device_cfg_t;

#define USB_UART_BRIDGE     1
#define UART_TRANSPARENT    2
#define PORT_DUAL_MODE      3

void Device_Config_Save(void);
void Device_Config_Load(void);

uint8_t PortMode_Get(void);
void PortMode_Set(uint8_t mode);

#endif
