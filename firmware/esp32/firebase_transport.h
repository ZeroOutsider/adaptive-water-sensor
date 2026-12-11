#pragma once

String urlEncode(const char *input) {
  const char hex[] = "0123456789ABCDEF";
  String encoded;
  while (*input) {
    const uint8_t c = static_cast<uint8_t>(*input++);
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') encoded += static_cast<char>(c);
    else { encoded += '%'; encoded += hex[c >> 4]; encoded += hex[c & 0x0F]; }
  }
  return encoded;
}

String firebaseEndpoint(const char *path) {
  String base = FIREBASE_DATABASE_URL;
  while (base.endsWith("/")) base.remove(base.length() - 1);
  return base + path + ".json?auth=" + urlEncode(FIREBASE_DATABASE_SECRET);
}

int firebaseRequest(const char *method, const char *path, const String *payload, String *response = nullptr) {
  if (WiFi.status() != WL_CONNECTED) return -1;
  WiFiClientSecure client;
  client.setCACert(FIREBASE_ROOT_CA);
  HTTPClient http;
  http.setTimeout(3500);
  if (!http.begin(client, firebaseEndpoint(path))) return -2;
  http.addHeader("Content-Type", "application/json");
  int code;
  if (strcmp(method, "GET") == 0) code = http.GET();
  else if (strcmp(method, "POST") == 0) code = http.POST(payload ? *payload : String("null"));
  else code = http.sendRequest(method, payload ? *payload : String("null"));
  if (response && code > 0) *response = http.getString();
  http.end();
  return code;
}

void pollFirebaseCommand() {
  String response;
  const int code = firebaseRequest("GET", "/devices/AWS-ESP32-01/commands/valveMode", nullptr, &response);
  if (code != HTTP_CODE_OK) { if (code > 0) Serial.printf("Firebase command read HTTP %d\n", code); return; }
  JsonDocument command;
  if (deserializeJson(command, response)) return;
  const char *mode = command["mode"] | "";
  const uint64_t requestedAt = command["requestedAt"] | static_cast<uint64_t>(0);
  const bool returnToAuto = command["returnToAuto"] | false;
  if (!commandBaselineLoaded) { lastCommandTimestamp = requestedAt; commandBaselineLoaded = true; return; }
  if (!requestedAt || requestedAt <= lastCommandTimestamp) return;
  if (strcmp(mode, "AUTO") == 0 || strcmp(mode, "MANUAL") == 0) {
    lastCommandTimestamp = requestedAt;
    portENTER_CRITICAL(&firebaseMux);
    pendingRemoteOperationMode = strcmp(mode, "MANUAL") == 0 ? 1 : 0;
    portEXIT_CRITICAL(&firebaseMux);
    Serial.printf("Firebase operation mode received: %s\n", mode);
    return;
  }
  Decision next;
  if (strcmp(mode, "STORE") == 0) next = Decision::STORE;
  else if (strcmp(mode, "REJECT") == 0) next = Decision::REJECT;
  else if (strcmp(mode, "DELAY") == 0) next = Decision::DELAY;
  else return;
  lastCommandTimestamp = requestedAt;
  portENTER_CRITICAL(&firebaseMux);
  pendingRemoteDecision = static_cast<int8_t>(next);
  pendingRemoteReturnToAuto = returnToAuto;
  portEXIT_CRITICAL(&firebaseMux);
  Serial.printf("Firebase valve command received: %s\n", decisionName(next));
}

String makeTelemetryJson(const Readings &r, Decision decision, const char *reason, bool manualMode) {
  JsonDocument data;
  if (isfinite(r.ph)) data["ph"] = r.ph; else data["ph"] = nullptr;
  if (isfinite(r.tds)) data["tds"] = r.tds; else data["tds"] = nullptr;
  if (isfinite(r.temperature)) data["temperatureC"] = r.temperature; else data["temperatureC"] = nullptr;
  if (isfinite(r.turbidityKal)) data["turbidityKal"] = r.turbidityKal; else data["turbidityKal"] = nullptr;
  data["turbidityRaw"] = r.turbidityRaw;
  data["decision"] = decisionName(decision);
  data["operationMode"] = manualMode ? "MANUAL" : "AUTO";
  data["message"] = reason;
  data["valves"]["storage"] = storageOpen;
  data["valves"]["drain"] = drainOpen;
  data["adaptive"]["ready"] = r.adaptiveReady;
  if (isfinite(r.phBaseline)) data["adaptive"]["phBaseline"] = r.phBaseline;
  if (isfinite(r.tdsBaseline)) data["adaptive"]["tdsBaseline"] = r.tdsBaseline;
  if (isfinite(r.turbidityBaseline)) data["adaptive"]["turbidityBaseline"] = r.turbidityBaseline;
  data["timestamp"][".sv"] = "timestamp";
  String json;
  serializeJson(data, json);
  return json;
}

void publishFirebaseData(const Readings &r, Decision decision, const char *reason, bool manualMode) {
  const String telemetry = makeTelemetryJson(r, decision, reason, manualMode);
  const int latestCode = firebaseRequest("PUT", "/devices/AWS-ESP32-01/telemetry/latest", &telemetry);
  JsonDocument heartbeat;
  heartbeat[".sv"] = "timestamp";
  String heartbeatJson;
  serializeJson(heartbeat, heartbeatJson);
  const int heartbeatCode = firebaseRequest("PUT", "/devices/AWS-ESP32-01/status/lastSeen", &heartbeatJson);
  if ((latestCode < 200 || latestCode >= 300) && latestCode != -1) Serial.printf("Firebase telemetry write HTTP %d\n", latestCode);
  if ((heartbeatCode < 200 || heartbeatCode >= 300) && heartbeatCode != -1) Serial.printf("Firebase heartbeat write HTTP %d\n", heartbeatCode);
  if (lastHistoryUpload == 0 || millis() - lastHistoryUpload >= Config::HISTORY_INTERVAL_MS) {
    const int historyCode = firebaseRequest("POST", "/devices/AWS-ESP32-01/telemetry/history", &telemetry);
    if (historyCode >= 200 && historyCode < 300) lastHistoryUpload = millis();
    else if (historyCode != -1) Serial.printf("Firebase history write HTTP %d\n", historyCode);
  }
}
