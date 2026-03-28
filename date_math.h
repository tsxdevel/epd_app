#pragma once

bool isLeapYear(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int daysInMonth(int y, int m) {
  const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (m == 2 && isLeapYear(y)) return 29;
  return days[m - 1];
}

// Add n days (n may be negative) to date y/m/d → *oy/*om/*od
void addDays(int y, int m, int d, int n, int* oy, int* om, int* od) {
  d += n;
  while (d > daysInMonth(y, m)) { d -= daysInMonth(y, m); m++; if (m > 12) { m = 1; y++; } }
  while (d < 1)                  { m--; if (m < 1) { m = 12; y--; } d += daysInMonth(y, m); }
  *oy = y; *om = m; *od = d;
}

// 0=Mon .. 6=Sun  (Tomohiko Sakamoto's algorithm, shifted)
int dayOfWeek(int y, int m, int d) {
  static const int t[] = {0,3,2,5,0,3,5,1,4,6,2,4};
  if (m < 3) y--;
  int dow = (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7;
  return (dow + 6) % 7;  // convert Sun=0 → Mon=0
}

// Return the Monday of the ISO week containing y/m/d
void getWeekMonday(int y, int m, int d, int* oy, int* om, int* od) {
  addDays(y, m, d, -dayOfWeek(y, m, d), oy, om, od);
}

// True if y/m/d falls within [sy/sm/sd .. ey/em/ed] inclusive
bool dateInRange(int y,  int m,  int d,
                 int sy, int sm, int sd,
                 int ey, int em, int ed) {
  int cur   = y  * 10000 + m  * 100 + d;
  int start = sy * 10000 + sm * 100 + sd;
  int end   = ey * 10000 + em * 100 + ed;
  return cur >= start && cur <= end;
}

// Parse "YYYY-MM-DD HH:MM" into components
void parseDateTime(const char* str, int* y, int* mo, int* d, int* h, int* mi) {
  *y = 0; *mo = 1; *d = 1; *h = 0; *mi = 0;
  if (!str || strlen(str) < 10) return;
  *y  = (str[0]-'0')*1000 + (str[1]-'0')*100 + (str[2]-'0')*10 + (str[3]-'0');
  *mo = (str[5]-'0')*10   + (str[6]-'0');
  *d  = (str[8]-'0')*10   + (str[9]-'0');
  if (strlen(str) >= 16) {
    *h  = (str[11]-'0')*10 + (str[12]-'0');
    *mi = (str[14]-'0')*10 + (str[15]-'0');
  }
}
