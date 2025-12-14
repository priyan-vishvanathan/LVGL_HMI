#ifndef CALLBACKS_H
#define CALLBACKS_H

#include <ArduinoJson.h>
#include "CanJsonComm.h"


extern String HandShake;
extern CanJsonComm canNode;

// Declare your handler
void handleJsonReceived(const JsonDocument &doc);


#endif