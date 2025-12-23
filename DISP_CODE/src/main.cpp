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
#include <SPIFFS.h>

int Mode = 0;

#define CANTX 15
#define CANRX 16
#define PIXEL_LED 6 

void handleJsonReceived(const JsonDocument& doc);

DynamicJsonDocument doc(2048); 
JsonArray programSteps = doc.to<JsonArray>();
Adafruit_NeoPixel strip(5, PIXEL_LED, NEO_GRB + NEO_KHZ800);

// CAN Node: HMI transmits on 0x200, receives on 0x100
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
    lv_obj_t *ta = (lv_obj_t *)lv_event_get_target(e);
    
    if(code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(objects.num_keypad, ta);
        lv_obj_clear_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    }
}

// Keyboard event handler
void keyboard_event_handler(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if(code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_obj_add_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    }
}


void ReadAndSendData() {
    DynamicJsonDocument &doc = StyleManager.getDoc();
    int StartStitch = doc["StartStitch"];
    int EndStitch = doc["EndStitch"];
    
    // Update UI textareas
    lv_textarea_set_text(objects.start_cut_count, String(StartStitch).c_str());
    lv_textarea_set_text(objects.end_cut_count, String(EndStitch).c_str());
    
    // Send via CAN
    Serial.println("→ Sending stored config via CAN...");
    canNode.sendJson(doc);
    Serial.println("  ✓ Config sent");
}

extern "C" void action_save_data(lv_event_t * e) {
    Serial.println("═══════════════════════════════════");

    // Get text from UI
    const char *StartStitch = lv_textarea_get_text(objects.start_cut_count);
    const char *EndStitch = lv_textarea_get_text(objects.end_cut_count);

    // Update JSON document
    DynamicJsonDocument &doc = StyleManager.getDoc();
    doc["StartStitch"] = atoi(StartStitch);
    doc["EndStitch"] = atoi(EndStitch);
    doc["start_state"] = lv_obj_has_state(objects.start_cut_state, LV_STATE_CHECKED);
    doc["end_state"] = lv_obj_has_state(objects.end_cut_state, LV_STATE_CHECKED);


    doc.remove("Startstitch_only");
    doc.remove("Endstitch_only");
    doc.remove("data_sent");

    // Print what we're sending
    Serial.println("→ Data to send:");
    serializeJsonPretty(doc, Serial);
    Serial.println();

    // Save to file system
    if(StyleManager.save()) {
        Serial.println("✓ Saved to file system");
    } else {
        Serial.println("✗ File save failed");
    }
    
    // Send via CAN
    Serial.println("→ Sending via CAN to 0x100...");
    canNode.sendJson(doc);
    Serial.println("✓ CAN transmission complete");
    
    // Update UI with saved values
    lv_textarea_set_text(objects.start_cut_count, String(doc["StartStitch"].as<int>()).c_str());
    lv_textarea_set_text(objects.end_cut_count, String(doc["EndStitch"].as<int>()).c_str());
    
    Serial.println("═══════════════════════════════════════\n");

    // LED feedback - Red flash
    for (int i = 2; i < strip.numPixels(); i++) {
        strip.setPixelColor(i, strip.Color(255, 24, 24));
        strip.show();
        delay(50);
    }
    delay(500);
    
    // LED feedback - Green (success)
    for (int i = 2; i < strip.numPixels(); i++) {
        strip.setPixelColor(i, strip.Color(57, 255, 20));
        strip.show();
        delay(50);
    }
}

void my_disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.writePixels((lgfx::rgb565_t *)px_map, w * h);
    tft.endWrite();
    lv_disp_flush_ready(disp);
}

void my_touchpad_read(lv_indev_t *indev, lv_indev_data_t *data) {
    uint16_t touchX, touchY;
    bool touched = tft.getTouch(&touchX, &touchY);
 
    if (!touched) {
        data->state = LV_INDEV_STATE_RELEASED;
    } else {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = touchX;
        data->point.y = touchY;
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);

    Serial.println("HMI SYSTEM STARTING...");
  
    
    // ===== INITIALIZE FILE SYSTEM =====
    Serial.print("→ Mounting SPIFFS... ");
    if(!SPIFFS.begin(true)) {
        Serial.println("FAILED");
    } else {
        Serial.println("OK");
    }
    
    // ===== INITIALIZE CAN BUS =====
    Serial.print("→ Initializing CAN Bus... ");
    canNode.begin();
    
    
    // ===== REGISTER CAN CALLBACK =====
    canNode.onJsonReceived(handleJsonReceived);
    Serial.println("  • Callback registered");
    
    // ===== INITIALIZE DISPLAY =====
    Serial.print("→ Initializing Display... ");
    tft.begin();
    tft.setRotation(0);
    tft.setBrightness(255);
    Serial.println("OK");
    
    // ===== INITIALIZE NEOPIXEL =====
    Serial.print("→ Initializing NeoPixel... ");
    strip.begin();
    strip.show();
    strip.setBrightness(50);
    Serial.println("OK");
    
    // ===== INITIALIZE LVGL =====
    Serial.print("→ Initializing LVGL... ");
    lv_init();
    lv_tick_set_cb((lv_tick_get_cb_t)millis);
    
    lv_display_t *disp = lv_display_create(TFT_HOR_RES, TFT_VER_RES);
    lv_display_set_flush_cb(disp, my_disp_flush);
    lv_display_set_buffers(disp, draw_buf, NULL, sizeof(draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, my_touchpad_read);
    Serial.println("OK");
    
    // ===== CREATE UI =====
    Serial.print("→ Creating UI screens... ");
    create_screens();
    loadScreen(SCREEN_ID_MAIN);
    Serial.println("OK");

    // ===== SETUP KEYBOARD =====
    lv_obj_add_flag(objects.num_keypad, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(objects.num_keypad, keyboard_event_handler, LV_EVENT_ALL, NULL);
    
    // Connect textareas to keyboard
    lv_obj_add_event_cb(objects.start_cut_count, textarea_focused, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(objects.end_cut_count, textarea_focused, LV_EVENT_FOCUSED, NULL);
    
    // Initial LVGL task
    lv_task_handler();
    ui_tick();

    // ===== STARTUP LED ANIMATION =====
    for (int i = 2; i < strip.numPixels(); i++) {
        strip.setPixelColor(i, strip.Color(57, 255, 20));
        strip.show();
        delay(50);
    }
    
    // Initialize config manager
    if (!StyleManager.begin()) {
        Serial.println("✗ ConfigManager init failed");
    }

    
    // ===== LOAD SAVED DATA FROM FLASH =====
    Serial.print("→ Loading saved data... ");
    DynamicJsonDocument &doc = StyleManager.getDoc();
    
    if (doc.containsKey("StartStitch") && doc.containsKey("EndStitch")) {
        int savedStartStitch = doc["StartStitch"];
        int savedEndStitch = doc["EndStitch"];
        
        // Restore values to textareas
        lv_textarea_set_text(objects.start_cut_count, String(savedStartStitch).c_str());
        lv_textarea_set_text(objects.end_cut_count, String(savedEndStitch).c_str());
        
        // Restore checkbox states if they exist
        if (doc.containsKey("start_state")) {
            if (doc["start_state"]) {
                lv_obj_add_state(objects.start_cut_state, LV_STATE_CHECKED);
            } else {
                lv_obj_clear_state(objects.start_cut_state, LV_STATE_CHECKED);
            }
        }
        
        if (doc.containsKey("end_state")) {
            if (doc["end_state"]) {
                lv_obj_add_state(objects.end_cut_state, LV_STATE_CHECKED);
            } else {
                lv_obj_clear_state(objects.end_cut_state, LV_STATE_CHECKED);
            }
        }
        
        Serial.printf("OK (Start: %d, End: %d)\n", savedStartStitch, savedEndStitch);
    } else {
        Serial.println("No saved data found");
    }
    
    Serial.println("     SYSTEM READY - HMI ACTIVE");
    Serial.println("═══════════════════════════════════════\n");
}
    


void loop() {
    // CRITICAL: Process CAN messages
    canNode.loop();
    
    // Process LVGL
    lv_task_handler();
    ui_tick();
    
    // Small delay for stability
    delay(5);
}