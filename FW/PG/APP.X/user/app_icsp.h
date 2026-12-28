#ifndef APP_ICSP_H
#define APP_ICSP_H

#include "common/libdef.h"
#include "app_common.h"
#include "project_cfg.h"

#define PIN_LOW 0
#define PIN_HIGH 1
#define PIN_HVP 2
#define PIN_PULSE_LOW 3
bool MCLR_PinSet(uint8_t mode);

void APP_ICSP_Init(void);
appstate_t APP_ICSP_Tasks(void);

#endif
