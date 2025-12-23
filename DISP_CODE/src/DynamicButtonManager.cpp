
// DynamicButtonManager.cpp
#include "DynamicButtonManager.h"
#include "ui/actions.h"
#include "ui/screens.h"

DynamicButtonManager::DynamicButtonManager(lv_obj_t *parent)
{
  parent_panel = parent;
}

bool DynamicButtonManager::begin()
{
  if (!SPIFFS.begin(true))
  {
    Serial.println("❌ Failed to mount SPIFFS");
    return false;
  }

  if (!SPIFFS.exists(filename))
  {
    Serial.println("⚡ Config file not found, saving defaults");
  }
  else
  {
    File file = SPIFFS.open(filename, "r");
    DynamicJsonDocument doc(2048);
    deserializeJson(doc, file);
    Serial.println("File exists, reading existing styles/////////////////////////////");
    serializeJsonPretty(doc, Serial);
    file.close();
  }

  return true;
}
