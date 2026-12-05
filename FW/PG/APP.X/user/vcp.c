#include "vcp.h"
#include "hardware.h"

static bool vcp_is_opened=false;

void VCP_Tasks(void)
{
    if(SUCCESS==USBDevice_Handle())
    {
        if(true==USB_CDCDataTerminalReady())
        {
            USB_CDCVirtualSerialPortHandler();

            if(vcp_is_opened==false)
            {
                vcp_is_opened=true;
                VCP_PortOpenedCallback();
            }
        }
        else
        {
            goto CLOSE_PORT;
        }
    }
    else
    {
        goto CLOSE_PORT;
    }
    
    return;
    
CLOSE_PORT:
    if(vcp_is_opened==true)
    {
        vcp_is_opened=false;
        VCP_PortClosedCallback();
    }
}

void VCP_Init(void)
{
    vcp_is_opened=false;
    USBDevice_Initialize();
    USB_Start();
    USB_CDCVirtualSerialPortInitialize();
}

void VCP_Deinit(void)
{
    vcp_is_opened=false;
    USB_Stop();
}

bool VCP_IsOpenned(void)
{
    return vcp_is_opened;
}

bool VCP_IsRxReady(void)
{
    if(!vcp_is_opened)
    {
        return false;
    }

    return USB_CDCRxReady();
}

uint8_t VCP_RxByte(void)
{
    if(!vcp_is_opened)
    {
        return 0;
    }

    uint8_t data;

    USB_CDCRead(&data);

    return data;
}

bool VCP_IsTxReady(void)
{
    if(!vcp_is_opened)
    {
        return false;
    }

    return !USB_CDCTxBusy();
}

void VCP_TxByte(uint8_t data)
{
    if(vcp_is_opened)
    {
        USB_CDCWrite(data);
    }
}
