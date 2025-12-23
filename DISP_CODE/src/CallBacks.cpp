#include <CallBacks.h>

void handleJsonReceived(const JsonDocument &doc)
{
  Serial.println("Received JSON:");
  serializeJsonPretty(doc, Serial);

  if (doc.containsKey("HandShake"))
  {
    HandShake = String((const char *)(doc["HandShake"]));
    Serial.println("HandShake: " + HandShake);
    StaticJsonDocument<64> docSend;
    docSend["HandShake"] = "Display";
    canNode.sendJson(docSend);
    delay(1000);
  }

  if (doc.containsKey("DataReceiveCompleted"))
  {
    Serial.println("DataReceiveCompleted");
  }

  if (doc.containsKey("PcsCountUp"))
  {

    Serial.println("PcsCountUp Received");
    // auto_total_pcs_cnt
  }

  Serial.println();
}
