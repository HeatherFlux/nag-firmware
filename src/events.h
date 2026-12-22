#pragma once
#include <Arduino.h>

struct QueuedEvent { const char* type; float weightG; bool hasWeight; time_t at; };

void eventsBegin(const String& server, const String& token);
void eventsPush(const char* type, float weightG, bool hasWeight);
// Try to deliver everything queued. Returns true if the queue is empty afterwards.
bool eventsFlush();
