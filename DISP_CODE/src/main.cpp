#include <Arduino.h>
#include <lvgl.h>
#include "lovyanGfxSetup.h"
#include "ui/ui.h"
#include "ui/actions.h"
#include "ui/images.h"
#include "config_handle.h"
#include <WiFi.h>
#include <time.h>
#include <CanJsonComm.h>
#include <Adafruit_NeoPixel.h>
#include "DynamicButtonManager.h"
int Mode = 0;

#define CANTX 15
#define CANRX 16
#define PIXEL_LED 6 




DynamicJsonDocument doc(2048); 
JsonArray programSteps = doc.to<JsonArray>();
Adafruit_NeoPixel strip(5, PIXEL_LED, NEO_GRB + NEO_KHZ800);
CanJsonComm canNode(0x200, 0x100, (gpio_num_t)CANTX, (gpio_num_t)CANRX);



#define TFT_HOR_RES SCREEN_WIDTH
#define TFT_VER_RES SCREEN_HEIGHT
#define DRAW_BUF_SIZE (TFT_HOR_RES * TFT_VER_RES / 10 * (LV_COLOR_DEPTH / 8))
 
uint32_t draw_buf[DRAW_BUF_SIZE / 4];
LGFX tft; 


String HandShake = "";
ConfigManager StyleManager("/StyleFile.json");
ConfigManager SelectedStyle("/SelectedStyleFile.json");
int ZoneNo = 0;
int stitchCount = 0;
extern lv_event_t g_eez_event;
extern bool g_eez_event_is_available;



// Textarea event handler
void textarea_focused(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta =(lv_obj_t *) lv_event_get_target(e);
    
    if(code == LV_EVENT_FOCUSED) {
        // Show keyboard and connect to this textarea
        lv_keyboard_set_textarea(objects.num_keypad, ta);
        lv_obj_clear_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    }
}

// Keyboard event handler (to hide when done)
void keyboard_event_handler(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if(code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        // Hide keyboard when user presses OK or Cancel
        lv_obj_add_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    }
}


void ReadAndSendData()
{


  DynamicJsonDocument &doc = StyleManager.getDoc();
  int StartStitch = doc["StartStitch"];
  int EndStitch = doc["EndStitch"];
  int suction_count =doc["suction_delay"];
  int piston_count =doc["piston_delay"];
  canNode.sendJson(doc);

  lv_textarea_set_text(objects.start_cut_count, String(StartStitch).c_str());
  lv_textarea_set_text(objects.end_cut_count, String(EndStitch).c_str());
  lv_textarea_set_text(objects.suction_delay,String(suction_count).c_str());
  lv_textarea_set_text(objects.piston_delay,String(piston_count).c_str());

}


extern "C" void action_save_data(lv_event_t * e){
  
  Serial.println("==== DATA PREPARING TO SEND =====");

  const char *StartStitch = lv_textarea_get_text(objects.start_cut_count);
  const char *EndStitch = lv_textarea_get_text(objects.end_cut_count);
  const char *suction_count = lv_textarea_get_text(objects.suction_delay);
  const char *piston_count =lv_textarea_get_text(objects.piston_delay);

  DynamicJsonDocument &doc = StyleManager.getDoc();
  doc["StartStitch"] = atoi(StartStitch);
  doc["EndStitch"] = atoi(EndStitch);
  doc["suction_Delay"]= atoi(suction_count);
  doc["piston_delay"]= atoi(piston_count);

  bool start_state = lv_obj_has_state(objects.start_cut_state, LV_STATE_CHECKED);
  bool end_state =  lv_obj_has_state(objects.end_cut_state, LV_STATE_CHECKED);
  bool suction_state = lv_obj_has_state(objects.suction_delay_state, LV_STATE_CHECKED);
  bool piston_position =lv_obj_has_state(objects.piston_state, LV_STATE_CHECKED);
  
  doc["start_state"] = start_state;
  doc["end_state"] = end_state;
  doc["suction_state"]= suction_state;
  doc["piston_state"] = piston_position;

 

  StyleManager.save();
  ReadAndSendData();

  for (int i = 2; i < strip.numPixels(); i++)
    {                                                     // For each pixel in strip...
      strip.setPixelColor(i, strip.Color(255, 24, 24)); //  Set pixel's color (in RAM)
      strip.show();                                       //  Update strip to match
      delay(50);                                          //  Pause for a moment
    }
    delay(2000);
    for (int i = 2; i < strip.numPixels(); i++)
    {                                                     // For each pixel in strip...
      strip.setPixelColor(i, strip.Color(57, 255, 20)); //  Set pixel's color (in RAM)
      strip.show();                                       //  Update strip to match
      delay(50);                                          //  Pause for a moment
    }



  Serial.println("-----** DATA SENT **------");
  Serial.println("--------------------------");

}


void my_disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
  uint32_t w = lv_area_get_width(area);
  uint32_t h = lv_area_get_height(area);
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.writePixels((lgfx::rgb565_t *)px_map, w * h);
  tft.endWrite();
 
  lv_disp_flush_ready(disp);
}
 


void my_touchpad_read(lv_indev_t *indev, lv_indev_data_t *data)
{
  uint16_t touchX, touchY;
  bool touched = tft.getTouch(&touchX, &touchY);
 
  if (!touched)
  {
    data->state = LV_INDEV_STATE_RELEASED;
  }
  else
  {
    data->state = LV_INDEV_STATE_PRESSED;
    data->point.x = touchX;
    data->point.y = touchY;
#if 0
    Serial.printf("x: %03d, y: %03d\n", data->point.x, data->point.y);
#endif
  }
}



void setup()
{
  Serial.begin(115200);
 
  delay(200);
 
  tft.begin();
  tft.setRotation(0);
  tft.setBrightness(255);

  strip.begin(); // INITIALIZE NeoPixel strip object (REQUIRED)
  strip.show();  // Turn OFF all pixels ASAP
  strip.setBrightness(50);
 
  lv_init();
  lv_tick_set_cb((lv_tick_get_cb_t)millis);
 
  /* Create a display. */
  lv_display_t *disp = lv_display_create(TFT_HOR_RES, TFT_VER_RES);
  lv_display_set_flush_cb(disp, my_disp_flush);
  lv_display_set_buffers(disp, draw_buf, NULL, sizeof(draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
 
  /* Initialize the (dummy) input device driver. */
  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER); /*Touchpad should have POINTER type*/
  lv_indev_set_read_cb(indev, my_touchpad_read);
 
  Serial.println("Setup done");
 
  create_screens();
  loadScreen(SCREEN_ID_MAIN);

  // Hide keyboard initially
    lv_obj_add_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    
    // Add keyboard event handler
    lv_obj_add_event_cb(objects.num_keypad, keyboard_event_handler, LV_EVENT_ALL, NULL);
    
    // Connect textareas to keyboard
    lv_obj_add_event_cb(objects.start_cut_count, textarea_focused, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(objects.end_cut_count, textarea_focused, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(objects.suction_delay, textarea_focused, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(objects.piston_delay, textarea_focused, LV_EVENT_FOCUSED, NULL);
 
  lv_task_handler(); /* Let LVGL do its work. */
  ui_tick();

  for (int i = 2; i < strip.numPixels(); i++)
    {                                                     // For each pixel in strip...
        strip.setPixelColor(i, strip.Color(57,255, 20)); //  Set pixel's color (in RAM)
        strip.show();                                       //  Update strip to match
        delay(50);                                          //  Pause for a moment
    }
}
 



void loop()
{
  lv_task_handler(); /* Let LVGL do its work. */
  ui_tick();
 
  delay(100);
}