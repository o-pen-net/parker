#pragma once
#include <unistd.h>
// By default a "task" is not started at all (the caller's test drives everything by hand). With STUB_REAL_TASKS a
// task is a real thread, for tests that talk to it over the network.
#ifdef STUB_REAL_TASKS
#include <thread>
inline int xTaskCreate(void (*fn)(void *), const char *, int, void *arg, int, void *) { std::thread(fn, arg).detach(); return 1; }
#else
inline int xTaskCreate(void (*)(void *), const char *, int, void *, int, void *) { return 0; }
#endif
inline void vTaskDelete(void *) {}
inline void vTaskDelay(int ms) { usleep(ms * 200); }       // five times faster than the board, to keep the tests short
inline unsigned uxTaskGetStackHighWaterMark(void *) { return 0; }
