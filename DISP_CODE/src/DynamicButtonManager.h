// DynamicButtonManager.h
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <lvgl.h>
#include "config_handle.h"
#include "ui/images.h"

struct StyleDATA
{
  int btnID;
  char *style;
};

struct LoadPrgmPage
{
  const char *style;
};
extern ConfigManager StyleManager;
extern ConfigManager SelectedStyle;
extern bool isParametersUnlocked;

class DynamicButtonManager
{

public:
  DynamicButtonManager(lv_obj_t *parent);
  bool begin();
  void loadButtons();
  void addButton(int btnID, const char *styleText);

private:
  lv_obj_t *parent_panel;
  // void selectDefaultStyle(lv_event_t *e);
  const char *filename = "/styles.json";
};
