#pragma once
#include "state.h"

void alarmUpdate();          // 주기적으로 호출
void alarmArm();
void alarmDisarm();
void alarmToggle();
const char* alarmStateName(AlarmState s);
