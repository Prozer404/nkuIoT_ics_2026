// include/monitor/monitor.h

#ifndef __MONITOR_H__

#define __MONITOR_H__



#include "common.h"



enum { NEMU_STOP, NEMU_RUNNING, NEMU_END, NEMU_QUIT };



typedef struct {

  int state;

} NEMUState;



extern NEMUState nemu_state;



void monitor_mainloop();

void execute_cmd(char *cmd);



#endif
