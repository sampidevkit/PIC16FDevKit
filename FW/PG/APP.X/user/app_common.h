#ifndef APP_COMMON_H
#define	APP_COMMON_H

#include "common/libdef.h"
#include "system/task_manager.h"
#include "system/system_tick.h"
#include "project_cfg.h"

typedef enum {
    APP_STATE_DONE = 0,
    APP_STATE_BUSY,
    APP_STATE_ERROR, // all tasks are error
    APP_STATE_MISSING, // 1 task is error
    APP_STATE_REBOOT
} appstate_t;

typedef struct {
    tick_timer_t Tick;
    uint8_t Next;
    uint8_t Backup;
    uint16_t Retry;
    appstate_t State;
} apptask_cxt_t;

#define apptask_set_Task(st)        do{AppTask.State=APP_STATE_DONE; AppTask.Retry=0; \
                                        AppTask.Backup=AppTask.Next; \
                                        AppTask.Next=st; \
                                        Tick_Timer_Reset(AppTask.Tick);}while(0)

#define apptask_set_TaskError(st)   do{AppTask.State=APP_STATE_ERROR; AppTask.Retry=0; \
                                        AppTask.Next=st; AppTask.Backup=st; \
                                        Tick_Timer_Reset(AppTask.Tick);}while(0)

#define apptask_set_BkTask(st)      AppTask.Backup=st

#define apptask_goback_prevState()      AppTask.Next=AppTask.Backup
#define apptask_set_retry(n)            AppTask.Retry=n
#define apptask_clr_retry()             AppTask.Retry=0
#define apptask_get_retry()             (AppTask.Retry)
#define apptask_increase_retry()        AppTask.Retry++
#define apptask_get_State()             (AppTask.Next)
#define appstate_get_State()            (AppTask.State)
#define appstate_set_State(e)           (AppTask.State=e)
#define appstate_clr_State()            AppTask.State=APP_STATE_DONE
#define apptask_clear_timer()           Tick_Timer_Reset(AppTask.Tick)
#define apptask_check_timer(ms)         Tick_Timer_Is_Over_Ms(AppTask.Tick, ms)

#endif

#endif	/* APP_COMMON_H */

