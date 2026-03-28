#pragma once

#define MAX_EVENTS 40

struct CalEvent {
  char subject[48];
  int  startYear, startMonth, startDay, startHour, startMin;
  int  endYear,   endMonth,   endDay,   endHour,   endMin;
  bool allDay;
};
