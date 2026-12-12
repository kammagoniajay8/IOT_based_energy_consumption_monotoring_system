#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <PZEM004Tv30.h>
#include <ESPmDNS.h> // Added for mDNS support

// Simple Wi-Fi credentials as requested
const char* ssid = "Ajay";
const char* password = "Kammagoni";

// Wi-Fi checking timer variables
unsigned long previousMillis = 0;
const long interval = 10000; // Check connection every 10 seconds
  
// Initialize the PZEM module on Hardware Serial 2 (ESP32 pins: RX2=16, TX2=17)
PZEM004Tv30 pzem(Serial2, 16, 17);

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

// HTML & JavaScript (AJAX) for the Web Dashboard
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>IoT Smart Energy Meter</title>
    <style>
        body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; text-align: center; background-color: #f4f7f6; color: #333; margin: 0; padding: 20px; }
        h2 { color: #0056b3; margin-bottom: 30px; }
        .grid { display: flex; flex-wrap: wrap; justify-content: center; gap: 20px; max-width: 800px; margin: auto; }
        .card { background: white; padding: 20px; border-radius: 12px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); width: 200px; }
        .card h3 { margin: 0; font-size: 1.2rem; color: #666; }
        .reading { font-size: 2rem; font-weight: bold; color: #222; margin: 10px 0 0 0; }
        .unit { font-size: 1rem; color: #888; }
    </style>
</head>
<body>
    <h2>Real-Time Energy Dashboard</h2>
    <div class="grid">
        <div class="card"><h3>Voltage</h3><p class="reading"><span id="voltage">--</span> <span class="unit">V</span></p></div>
        <div class="card"><h3>Current</h3><p class="reading"><span id="current">--</span> <span class="unit">A</span></p></div>
        <div class="card"><h3>Power</h3><p class="reading"><span id="power">--</span> <span class="unit">W</span></p></div>
        <div class="card"><h3>Energy</h3><p class="reading"><span id="energy">--</span> <span class="unit">kWh</span></p></div>
        <div class="card"><h3>Frequency</h3><p class="reading"><span id="frequency">--</span> <span class="unit">Hz</span></p></div>
        <div class="card"><h3>Power Factor</h3><p class="reading"><span id="pf">--</span></p></div>
    </div>
    
    <script>
        // Fetch data from the ESP32 every 2 seconds without refreshing the page
        setInterval(function() {
            fetch('/data')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('voltage').innerText = data.voltage;
                    document.getElementById('current').innerText = data.current;
                    document.getElementById('power').innerText = data.power;
                    document.getElementById('energy').innerText = data.energy;
                    document.getElementById('frequency').innerText = data.frequency;
                    document.getElementById('pf').innerText = data.pf;
                })
                .catch(error => console.error("Error fetching data:", error));
        }, 2000);
    </script>
</body>
</html>
)rawliteral";

void setup() {
    Serial.begin(115200);
    
    // Connect to Wi-Fi
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    Serial.print("Connecting to Wi-Fi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        Serial.print(".");
    }
    Serial.println("\nConnected to Wi-Fi");
    Serial.print("Dashboard IP Address: ");
    Serial.println(WiFi.localIP());

    // Start mDNS responder
    if (!MDNS.begin("energymeter")) {
        Serial.println("Error setting up MDNS responder!");
    } else {
        Serial.println("mDNS responder started. You can now access the dashboard at: http://energymeter.local");
    }

    // Route for root / web page
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send_P(200, "text/html", index_html);
    });

    // API endpoint for fetching sensor JSON data
    server.on("/data", HTTP_GET, [](AsyncWebServerRequest *request){
        float voltage = pzem.voltage();
        float current = pzem.current();
        float power = pzem.power();
        float energy = pzem.energy();
        float frequency = pzem.frequency();
        float pf = pzem.pf();
        
        // Handle read errors
        if(isnan(voltage)) { voltage = 0.0; current = 0.0; power = 0.0; energy = 0.0; frequency = 0.0; pf = 0.0; }

        // Construct JSON response
        String json = "{";
        json += "\"voltage\":\"" + String(voltage, 1) + "\",";
        json += "\"current\":\"" + String(current, 3) + "\",";
        json += "\"power\":\"" + String(power, 1) + "\",";
        json += "\"energy\":\"" + String(energy, 3) + "\",";
        json += "\"frequency\":\"" + String(frequency, 1) + "\",";
        json += "\"pf\":\"" + String(pf, 2) + "\"";
        json += "}";
        
        request->send(200, "application/json", json);
    });

    // Start the server
    server.begin();
}

void loop() {
    unsigned long currentMillis = millis();
    
    // Non-blocking Wi-Fi auto-reconnect logic
    if ((WiFi.status() != WL_CONNECTED) && (currentMillis - previousMillis >= interval)) {
        Serial.print(millis());
        Serial.println(" - Wi-Fi disconnected. Attempting to reconnect...");
        WiFi.disconnect();
        WiFi.reconnect();
        previousMillis = currentMillis;
    }
}
