#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <DHT.h>
#include <Preferences.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <string.h>

namespace DeviceConfig {
constexpr uint8_t dhtPin = 4;
constexpr uint8_t dhtType = DHT11;
constexpr uint8_t relayPin = 26;
constexpr bool relayActiveHigh = true;

constexpr uint8_t tftSckPin = 18;
constexpr uint8_t tftMosiPin = 23;
constexpr uint8_t tftCsPin = 25;
constexpr uint8_t tftDcPin = 27;
constexpr uint8_t tftResetPin = 33;
constexpr uint8_t tftBacklightPin = 32;
constexpr uint16_t tftWidth = 240;
constexpr uint16_t tftHeight = 240;

constexpr uint16_t tcpPort = 5000;
constexpr uint16_t modbusTcpPort = 502;
constexpr uint8_t modbusUnitId = 1;
constexpr uint16_t udpPort = 5001;
constexpr unsigned long heartbeatIntervalMs = 3000;
constexpr unsigned long sensorIntervalMs = 2000;
constexpr unsigned long wifiConnectTimeoutMs = 15000;
constexpr unsigned long displayRefreshIntervalMs = 500;
constexpr unsigned long displayRotationIntervalMs = 5000;
constexpr unsigned long alarmBlinkIntervalMs = 500;
constexpr size_t maximumCommandLength = 256;
constexpr size_t maximumModbusFrameLength = 260;
}

enum class CommandChannel {
    Serial,
    Tcp
};

enum class DisplayPage : uint8_t {
    Overview = 0,
    Network = 1,
    Alarm = 2,
    Diagnostics = 3
};

DHT dht(DeviceConfig::dhtPin, DeviceConfig::dhtType);
Preferences preferences;
WiFiServer tcpServer(DeviceConfig::tcpPort);
WiFiClient tcpClient;
WiFiServer modbusServer(DeviceConfig::modbusTcpPort);
WiFiClient modbusClient;
WiFiUDP udpSocket;
Adafruit_ST7789 tft(DeviceConfig::tftCsPin,
                    DeviceConfig::tftDcPin,
                    DeviceConfig::tftResetPin);

String serialReceiveBuffer;
String tcpReceiveBuffer;
uint8_t modbusReceiveBuffer[DeviceConfig::maximumModbusFrameLength];
size_t modbusReceiveLength = 0;
String pendingWifiSsid;
String pendingWifiPassword;
String lastCommand = "BOOT";

unsigned long lastHeartbeatTime = 0;
unsigned long lastSensorTime = 0;
unsigned long wifiConnectStartedAt = 0;
unsigned long lastDisplayRefreshTime = 0;
unsigned long lastDisplayRotationTime = 0;
unsigned long lastAlarmBlinkTime = 0;

unsigned long serialCommandCount = 0;
unsigned long tcpCommandCount = 0;
unsigned long udpPacketCount = 0;
unsigned long transmittedLineCount = 0;
unsigned long protocolErrorCount = 0;
unsigned long sensorErrorCount = 0;
unsigned long wifiConnectionAttemptCount = 0;
unsigned long tcpClientConnectionCount = 0;
unsigned long modbusClientConnectionCount = 0;
unsigned long modbusRequestCount = 0;
unsigned long modbusExceptionCount = 0;

bool serialSensorStreamingEnabled = false;
bool tcpSensorStreamingEnabled = false;
bool relayEnabled = false;
bool wifiConnecting = false;
bool wifiConnectedAnnounced = false;
bool tcpServerStarted = false;
bool modbusServerStarted = false;
bool udpServiceStarted = false;

bool screenInitialized = false;
bool screenDirty = true;
bool screenFrameDirty = true;
bool displayAutoRotate = true;
bool displayBacklightEnabled = true;
bool alarmBlinkState = false;

bool sensorHealthy = false;
bool temperatureAlarmActive = false;
bool humidityAlarmActive = false;
bool sensorFaultAlarmActive = false;
float latestTemperature = NAN;
float latestHumidity = NAN;
float temperatureAlarmLimit = 30.0F;
float humidityAlarmLimit = 75.0F;

DisplayPage currentDisplayPage = DisplayPage::Overview;
DisplayPage previousNonAlarmPage = DisplayPage::Overview;
DisplayPage renderedDisplayPage = DisplayPage::Alarm;

String displayPageName(DisplayPage page)
{
    switch (page) {
    case DisplayPage::Overview:
        return "OVERVIEW";
    case DisplayPage::Network:
        return "NETWORK";
    case DisplayPage::Alarm:
        return "ALARM";
    case DisplayPage::Diagnostics:
        return "DIAGNOSTICS";
    }

    return "OVERVIEW";
}

bool anyAlarmActive()
{
    return temperatureAlarmActive
           || humidityAlarmActive
           || sensorFaultAlarmActive;
}

String formatUptime(unsigned long milliseconds)
{
    const unsigned long totalSeconds = milliseconds / 1000;
    const unsigned long days = totalSeconds / 86400;
    const unsigned long hours = (totalSeconds % 86400) / 3600;
    const unsigned long minutes = (totalSeconds % 3600) / 60;
    const unsigned long seconds = totalSeconds % 60;

    char buffer[24];
    snprintf(buffer,
             sizeof(buffer),
             "%lud %02lu:%02lu:%02lu",
             days,
             hours,
             minutes,
             seconds);
    return String(buffer);
}

void setTextStyle(uint16_t color, uint8_t size)
{
    tft.setTextColor(color);
    tft.setTextSize(size);
    tft.setTextWrap(false);
}

void applyBacklight()
{
    digitalWrite(DeviceConfig::tftBacklightPin,
                 displayBacklightEnabled ? HIGH : LOW);
}

void drawDisplayFrame(const String &title, uint16_t accentColor)
{
    if (!screenInitialized || !displayBacklightEnabled) {
        return;
    }

    tft.fillScreen(ST77XX_BLACK);
    tft.fillRect(0, 0, DeviceConfig::tftWidth, 32, accentColor);
    tft.drawRect(0, 0, DeviceConfig::tftWidth, DeviceConfig::tftHeight, accentColor);

    setTextStyle(ST77XX_WHITE, 2);
    tft.setCursor(8, 9);
    tft.print("EDGELINK");

    setTextStyle(ST77XX_WHITE, 1);
    const int16_t titleX = max(126, 230 - static_cast<int16_t>(title.length() * 6));
    tft.setCursor(titleX, 12);
    tft.print(title);

    tft.fillRect(0, 216, DeviceConfig::tftWidth, 24, 0x1082);
}

void drawDisplayFooter()
{
    if (!screenInitialized || !displayBacklightEnabled) {
        return;
    }

    tft.fillRect(1, 216, DeviceConfig::tftWidth - 2, 23, 0x1082);
    setTextStyle(0xBDF7, 1);
    tft.setCursor(7, 224);
    tft.print(displayAutoRotate ? "AUTO" : "MANUAL");
    tft.print(" | ");
    tft.print(formatUptime(millis()));

    if (WiFi.status() == WL_CONNECTED) {
        tft.setCursor(178, 224);
        tft.print(WiFi.RSSI());
        tft.print("dB");
    }
}

void drawAlarmBorder()
{
    if (!screenInitialized || !displayBacklightEnabled) {
        return;
    }

    const uint16_t borderColor = anyAlarmActive()
                                     ? alarmBlinkState
                                           ? ST77XX_RED
                                           : ST77XX_YELLOW
                                     : 0x39E7;

    for (uint8_t offset = 0; offset < 4; ++offset) {
        tft.drawRect(offset,
                     offset,
                     DeviceConfig::tftWidth - offset * 2,
                     DeviceConfig::tftHeight - offset * 2,
                     borderColor);
    }
}

void renderOverviewPage(bool fullFrame)
{
    if (fullFrame) {
        drawDisplayFrame("OVERVIEW", 0x03EF);
    }

    tft.fillRect(5, 36, 230, 176, ST77XX_BLACK);

    setTextStyle(0x7DFF, 1);
    tft.setCursor(12, 44);
    tft.print("TEMPERATURE");

    setTextStyle(ST77XX_WHITE, 4);
    tft.setCursor(12, 59);
    if (sensorHealthy) {
        tft.print(latestTemperature, 1);
    } else {
        tft.print("--");
    }

    setTextStyle(0x7DFF, 2);
    tft.setCursor(118, 70);
    tft.print("C");

    setTextStyle(0x7FEF, 1);
    tft.setCursor(12, 104);
    tft.print("HUMIDITY");

    setTextStyle(ST77XX_WHITE, 4);
    tft.setCursor(12, 119);
    if (sensorHealthy) {
        tft.print(latestHumidity, 1);
    } else {
        tft.print("--");
    }

    setTextStyle(0x7FEF, 2);
    tft.setCursor(118, 130);
    tft.print("%");

    const uint16_t relayColor = relayEnabled ? 0x07E0 : 0x4208;
    tft.fillRoundRect(12, 166, 104, 34, 6, relayColor);
    setTextStyle(ST77XX_WHITE, 2);
    tft.setCursor(23, 176);
    tft.print("RELAY ");
    tft.print(relayEnabled ? "ON" : "OFF");

    const uint16_t healthColor = anyAlarmActive() ? ST77XX_RED : 0x07E0;
    tft.fillRoundRect(124, 166, 104, 34, 6, healthColor);
    setTextStyle(ST77XX_WHITE, 1);
    tft.setCursor(139, 180);
    tft.print(anyAlarmActive() ? "ALARM ACTIVE" : "SYSTEM NORMAL");
}

void renderNetworkPage(bool fullFrame)
{
    if (fullFrame) {
        drawDisplayFrame("NETWORK", 0x001F);
    }

    tft.fillRect(5, 36, 230, 176, ST77XX_BLACK);

    setTextStyle(0x7DFF, 1);
    tft.setCursor(10, 44);
    tft.print("WI-FI");

    setTextStyle(ST77XX_WHITE, 2);
    tft.setCursor(10, 60);
    tft.print(WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");

    setTextStyle(0xBDF7, 1);
    tft.setCursor(10, 88);
    tft.print("SSID ");
    if (WiFi.status() == WL_CONNECTED) {
        String ssid = WiFi.SSID();
        if (ssid.length() > 22) {
            ssid = ssid.substring(0, 22);
        }
        tft.print(ssid);
    } else {
        tft.print("--");
    }

    tft.setCursor(10, 108);
    tft.print("IP   ");
    tft.print(WiFi.status() == WL_CONNECTED
                  ? WiFi.localIP().toString()
                  : String("--"));

    tft.setCursor(10, 128);
    tft.print("RSSI ");
    if (WiFi.status() == WL_CONNECTED) {
        tft.print(WiFi.RSSI());
        tft.print(" dBm");
    } else {
        tft.print("--");
    }

    tft.setCursor(10, 148);
    tft.print("CUSTOM TCP ");
    tft.print(tcpClient && tcpClient.connected()
                  ? "ONLINE"
                  : "WAITING");

    tft.setCursor(10, 168);
    tft.print("MODBUS 502 ");
    tft.print(modbusClient && modbusClient.connected()
                  ? "ONLINE"
                  : "WAITING");

    tft.setCursor(10, 188);
    tft.print("UDP 5001 ");
    tft.print(udpServiceStarted ? "LISTENING" : "STOPPED");
}

void renderAlarmPage(bool fullFrame)
{
    if (fullFrame) {
        drawDisplayFrame("ALARM", anyAlarmActive() ? ST77XX_RED : 0x07E0);
    }

    tft.fillRect(5, 36, 230, 176, ST77XX_BLACK);

    setTextStyle(anyAlarmActive() ? ST77XX_RED : 0x07E0, 3);
    tft.setCursor(12, 46);
    tft.print(anyAlarmActive() ? "LOCAL ALARM" : "SYSTEM OK");

    setTextStyle(ST77XX_WHITE, 1);
    tft.setCursor(12, 84);
    tft.print("TEMP ");
    if (sensorHealthy) {
        tft.print(latestTemperature, 1);
    } else {
        tft.print("--");
    }
    tft.print(" / ");
    tft.print(temperatureAlarmLimit, 1);
    tft.print(" C");

    tft.setCursor(12, 108);
    tft.print("HUM  ");
    if (sensorHealthy) {
        tft.print(latestHumidity, 1);
    } else {
        tft.print("--");
    }
    tft.print(" / ");
    tft.print(humidityAlarmLimit, 1);
    tft.print(" %");

    tft.setCursor(12, 132);
    tft.print("DHT11 ");
    tft.print(sensorFaultAlarmActive ? "FAULT" : "OK");

    tft.setCursor(12, 156);
    tft.print("TEMP HIGH ");
    tft.print(temperatureAlarmActive ? "YES" : "NO");

    tft.setCursor(12, 180);
    tft.print("HUM HIGH  ");
    tft.print(humidityAlarmActive ? "YES" : "NO");
}

void renderDiagnosticsPage(bool fullFrame)
{
    if (fullFrame) {
        drawDisplayFrame("DIAGNOSTICS", 0x801F);
    }

    tft.fillRect(5, 36, 230, 176, ST77XX_BLACK);

    setTextStyle(0xBDF7, 1);
    tft.setCursor(9, 42);
    tft.print("FW       1.6.0");

    tft.setCursor(9, 60);
    tft.print("UPTIME   ");
    tft.print(formatUptime(millis()));

    tft.setCursor(9, 78);
    tft.print("SER CMD  ");
    tft.print(serialCommandCount);

    tft.setCursor(9, 96);
    tft.print("TCP CMD  ");
    tft.print(tcpCommandCount);

    tft.setCursor(9, 114);
    tft.print("UDP RX   ");
    tft.print(udpPacketCount);

    tft.setCursor(9, 132);
    tft.print("MB REQ   ");
    tft.print(modbusRequestCount);

    tft.setCursor(9, 150);
    tft.print("MB EXC   ");
    tft.print(modbusExceptionCount);

    tft.setCursor(9, 168);
    tft.print("DHT ERR  ");
    tft.print(sensorErrorCount);

    String command = lastCommand;
    if (command.length() > 26) {
        command = command.substring(0, 26);
    }
    tft.setCursor(9, 190);
    tft.print("LAST ");
    tft.print(command);
}

void renderDisplay()
{
    if (!screenInitialized || !displayBacklightEnabled) {
        return;
    }

    const bool fullFrame = screenFrameDirty
                           || renderedDisplayPage != currentDisplayPage;

    switch (currentDisplayPage) {
    case DisplayPage::Overview:
        renderOverviewPage(fullFrame);
        break;
    case DisplayPage::Network:
        renderNetworkPage(fullFrame);
        break;
    case DisplayPage::Alarm:
        renderAlarmPage(fullFrame);
        break;
    case DisplayPage::Diagnostics:
        renderDiagnosticsPage(fullFrame);
        break;
    }

    drawDisplayFooter();
    drawAlarmBorder();

    renderedDisplayPage = currentDisplayPage;
    screenFrameDirty = false;
    screenDirty = false;
}

void setDisplayPage(DisplayPage page, bool persist)
{
    if (anyAlarmActive() && page != DisplayPage::Alarm) {
        return;
    }

    if (page != DisplayPage::Alarm) {
        previousNonAlarmPage = page;
    }

    if (currentDisplayPage == page) {
        return;
    }

    currentDisplayPage = page;
    screenFrameDirty = true;
    screenDirty = true;
    lastDisplayRotationTime = millis();

    if (persist) {
        preferences.putUChar("disp_page",
                             static_cast<uint8_t>(currentDisplayPage));
    }
}

DisplayPage nextAutomaticPage(DisplayPage page)
{
    if (page == DisplayPage::Overview) {
        return DisplayPage::Network;
    }

    if (page == DisplayPage::Network) {
        return DisplayPage::Diagnostics;
    }

    return DisplayPage::Overview;
}

bool parseDisplayPage(const String &rawValue, DisplayPage &page)
{
    String value = rawValue;
    value.trim();
    value.toUpperCase();

    if (value == "OVERVIEW" || value == "0") {
        page = DisplayPage::Overview;
        return true;
    }

    if (value == "NETWORK" || value == "1") {
        page = DisplayPage::Network;
        return true;
    }

    if (value == "ALARM" || value == "2") {
        page = DisplayPage::Alarm;
        return true;
    }

    if (value == "DIAGNOSTICS" || value == "DIAG" || value == "3") {
        page = DisplayPage::Diagnostics;
        return true;
    }

    return false;
}

bool parseFloatValue(String valueText, float &value)
{
    valueText.trim();
    if (valueText.length() == 0) {
        return false;
    }

    char *endPointer = nullptr;
    value = strtof(valueText.c_str(), &endPointer);

    if (endPointer == valueText.c_str() || *endPointer != '\0') {
        return false;
    }

    return !isnan(value) && !isinf(value);
}

String displayStatusLine()
{
    return "DISPLAY:PAGE=" + displayPageName(currentDisplayPage)
           + ";AUTO=" + String(displayAutoRotate ? "ON" : "OFF")
           + ";BACKLIGHT=" + String(displayBacklightEnabled ? "ON" : "OFF")
           + ";UPTIME=" + String(millis())
           + ";FW=1.6.0";
}

String alarmStatusLine()
{
    return "ALARM:STATUS;TEMP_HIGH="
           + String(temperatureAlarmActive ? "1" : "0")
           + ";HUM_HIGH="
           + String(humidityAlarmActive ? "1" : "0")
           + ";SENSOR_FAULT="
           + String(sensorFaultAlarmActive ? "1" : "0")
           + ";TEMP_LIMIT=" + String(temperatureAlarmLimit, 1)
           + ";HUM_LIMIT=" + String(humidityAlarmLimit, 1);
}

void initializeDisplay()
{
    pinMode(DeviceConfig::tftBacklightPin, OUTPUT);
    applyBacklight();

    SPI.begin(DeviceConfig::tftSckPin,
              -1,
              DeviceConfig::tftMosiPin,
              DeviceConfig::tftCsPin);

    tft.init(DeviceConfig::tftWidth, DeviceConfig::tftHeight);
    tft.setRotation(0);
    tft.invertDisplay(false);
    screenInitialized = true;

    if (displayBacklightEnabled) {
        tft.fillScreen(ST77XX_BLACK);
        tft.drawRect(0, 0, 240, 240, 0x03EF);
        setTextStyle(0x7DFF, 3);
        tft.setCursor(36, 76);
        tft.print("EDGELINK");
        setTextStyle(ST77XX_WHITE, 2);
        tft.setCursor(52, 118);
        tft.print("LOCAL HMI");
        setTextStyle(0xBDF7, 1);
        tft.setCursor(65, 154);
        tft.print("FW 1.6.0");
    }
}

void loadDisplaySettings()
{
    temperatureAlarmLimit = preferences.getFloat("temp_lim", 30.0F);
    humidityAlarmLimit = preferences.getFloat("hum_lim", 75.0F);
    displayAutoRotate = preferences.getBool("disp_auto", true);
    displayBacklightEnabled = preferences.getBool("backlight", true);

    const uint8_t storedPage = preferences.getUChar("disp_page", 0);
    currentDisplayPage = storedPage <= 3
                             ? static_cast<DisplayPage>(storedPage)
                             : DisplayPage::Overview;

    if (currentDisplayPage == DisplayPage::Alarm) {
        currentDisplayPage = DisplayPage::Overview;
    }

    previousNonAlarmPage = currentDisplayPage;
}

void updateLocalAlarmState()
{
    const bool alarmWasActive = anyAlarmActive();

    if (!sensorHealthy) {
        sensorFaultAlarmActive = true;
    } else {
        sensorFaultAlarmActive = false;

        if (!temperatureAlarmActive
            && latestTemperature >= temperatureAlarmLimit) {
            temperatureAlarmActive = true;
        } else if (temperatureAlarmActive
                   && latestTemperature <= temperatureAlarmLimit - 1.0F) {
            temperatureAlarmActive = false;
        }

        if (!humidityAlarmActive
            && latestHumidity >= humidityAlarmLimit) {
            humidityAlarmActive = true;
        } else if (humidityAlarmActive
                   && latestHumidity <= humidityAlarmLimit - 3.0F) {
            humidityAlarmActive = false;
        }
    }

    const bool alarmIsActive = anyAlarmActive();

    if (!alarmWasActive && alarmIsActive) {
        if (currentDisplayPage != DisplayPage::Alarm) {
            previousNonAlarmPage = currentDisplayPage;
        }
        currentDisplayPage = DisplayPage::Alarm;
        screenFrameDirty = true;
    } else if (alarmWasActive && !alarmIsActive
               && currentDisplayPage == DisplayPage::Alarm) {
        currentDisplayPage = previousNonAlarmPage;
        screenFrameDirty = true;
    }

    screenDirty = true;
}

void updateLocalSensorState(float temperature,
                            float humidity,
                            bool healthy)
{
    sensorHealthy = healthy;

    if (healthy) {
        latestTemperature = temperature;
        latestHumidity = humidity;
    } else {
        ++sensorErrorCount;
    }

    updateLocalAlarmState();
}

void sendSerialLine(const String &line)
{
    Serial.println(line);
    ++transmittedLineCount;
    screenDirty = true;
}

void sendTcpLine(const String &line)
{
    if (!tcpClient || !tcpClient.connected()) {
        return;
    }

    tcpClient.println(line);
    ++transmittedLineCount;
    screenDirty = true;
}

void sendLine(CommandChannel channel, const String &line)
{
    if (channel == CommandChannel::Serial) {
        sendSerialLine(line);
    } else {
        sendTcpLine(line);
    }
}

void broadcastLine(const String &line)
{
    sendSerialLine(line);
    sendTcpLine(line);
}

String wifiStatusLine()
{
    if (WiFi.status() == WL_CONNECTED) {
        return "WIFI:CONNECTED;SSID=" + WiFi.SSID()
               + ";IP=" + WiFi.localIP().toString()
               + ";RSSI=" + String(WiFi.RSSI())
               + ";TCP_PORT=" + String(DeviceConfig::tcpPort)
               + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
               + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
               + ";UDP_PORT=" + String(DeviceConfig::udpPort);
    }

    if (wifiConnecting) {
        return "WIFI:CONNECTING;SSID=" + pendingWifiSsid
               + ";TCP_PORT=" + String(DeviceConfig::tcpPort)
               + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
               + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
               + ";UDP_PORT=" + String(DeviceConfig::udpPort);
    }

    const String savedSsid = preferences.getString("ssid", "");
    if (savedSsid.length() == 0) {
        return "WIFI:UNCONFIGURED;TCP_PORT=" + String(DeviceConfig::tcpPort)
               + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
               + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
               + ";UDP_PORT=" + String(DeviceConfig::udpPort);
    }

    return "WIFI:DISCONNECTED;SSID=" + savedSsid
           + ";TCP_PORT=" + String(DeviceConfig::tcpPort)
           + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
           + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
           + ";UDP_PORT=" + String(DeviceConfig::udpPort);
}

void publishWifiStatus(CommandChannel channel)
{
    sendLine(channel, wifiStatusLine());
}

void publishRelayState()
{
    broadcastLine(relayEnabled ? "RELAY:ON" : "RELAY:OFF");
    screenDirty = true;
}

void applyRelayState(bool enabled)
{
    relayEnabled = enabled;

    const uint8_t outputLevel = relayEnabled == DeviceConfig::relayActiveHigh
                                    ? HIGH
                                    : LOW;
    digitalWrite(DeviceConfig::relayPin, outputLevel);
    publishRelayState();
}

bool readSensor(float &temperature, float &humidity)
{
    humidity = dht.readHumidity();
    temperature = dht.readTemperature();
    const bool healthy = !isnan(humidity) && !isnan(temperature);
    updateLocalSensorState(temperature, humidity, healthy);
    return healthy;
}

bool publishSensorReading(CommandChannel channel)
{
    float temperature = 0.0F;
    float humidity = 0.0F;

    if (!readSensor(temperature, humidity)) {
        sendLine(channel, "SENSOR:ERROR=READ_FAILED");
        return false;
    }

    sendLine(channel,
             "SENSOR:TEMP=" + String(temperature, 1)
                 + ";HUM=" + String(humidity, 1));
    return true;
}

void publishStreamingSensorReading()
{
    float temperature = 0.0F;
    float humidity = 0.0F;

    if (!readSensor(temperature, humidity)) {
        if (serialSensorStreamingEnabled) {
            sendSerialLine("SENSOR:ERROR=READ_FAILED");
        }
        if (tcpSensorStreamingEnabled) {
            sendTcpLine("SENSOR:ERROR=READ_FAILED");
        }
        return;
    }

    const String line = "SENSOR:TEMP=" + String(temperature, 1)
                        + ";HUM=" + String(humidity, 1);

    if (serialSensorStreamingEnabled) {
        sendSerialLine(line);
    }
    if (tcpSensorStreamingEnabled) {
        sendTcpLine(line);
    }
}

void sampleSensorForLocalDisplay()
{
    float temperature = 0.0F;
    float humidity = 0.0F;
    readSensor(temperature, humidity);
}

void stopTcpClient()
{
    if (tcpClient) {
        tcpClient.stop();
    }
    tcpReceiveBuffer = "";
    tcpSensorStreamingEnabled = false;
    screenDirty = true;
}


uint16_t readModbusWord(const uint8_t *data)
{
    return static_cast<uint16_t>(data[0] << 8U)
           | static_cast<uint16_t>(data[1]);
}

void writeModbusWord(uint8_t *data, uint16_t value)
{
    data[0] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
    data[1] = static_cast<uint8_t>(value & 0xFFU);
}

void sendModbusResponse(uint16_t transactionId,
                        uint8_t unitId,
                        uint8_t functionCode,
                        const uint8_t *payload,
                        size_t payloadLength)
{
    if (!modbusClient || !modbusClient.connected()) {
        return;
    }

    uint8_t response[DeviceConfig::maximumModbusFrameLength];
    const size_t totalLength = 8U + payloadLength;
    if (totalLength > sizeof(response)) {
        ++modbusExceptionCount;
        ++protocolErrorCount;
        return;
    }

    writeModbusWord(response, transactionId);
    writeModbusWord(response + 2, 0);
    writeModbusWord(response + 4,
                     static_cast<uint16_t>(payloadLength + 2U));
    response[6] = unitId;
    response[7] = functionCode;

    if (payloadLength > 0 && payload != nullptr) {
        memcpy(response + 8, payload, payloadLength);
    }

    modbusClient.write(response, totalLength);
    screenDirty = true;
}

void sendModbusException(uint16_t transactionId,
                         uint8_t unitId,
                         uint8_t functionCode,
                         uint8_t exceptionCode)
{
    const uint8_t payload[] = { exceptionCode };
    sendModbusResponse(transactionId,
                       unitId,
                       static_cast<uint8_t>(functionCode | 0x80U),
                       payload,
                       sizeof(payload));
    ++modbusExceptionCount;
    ++protocolErrorCount;
    screenDirty = true;
}

bool readModbusCoil(uint16_t address, bool &value)
{
    switch (address) {
    case 0:
        value = relayEnabled;
        return true;
    case 1:
        value = displayAutoRotate;
        return true;
    case 2:
        value = displayBacklightEnabled;
        return true;
    default:
        return false;
    }
}

bool readModbusDiscreteInput(uint16_t address, bool &value)
{
    switch (address) {
    case 0:
        value = temperatureAlarmActive;
        return true;
    case 1:
        value = humidityAlarmActive;
        return true;
    case 2:
        value = sensorFaultAlarmActive;
        return true;
    case 3:
        value = WiFi.status() == WL_CONNECTED;
        return true;
    default:
        return false;
    }
}

bool readModbusInputRegister(uint16_t address, uint16_t &value)
{
    const uint32_t uptimeSeconds = millis() / 1000UL;

    switch (address) {
    case 0:
        value = sensorHealthy
                    ? static_cast<uint16_t>(
                          static_cast<int16_t>(roundf(latestTemperature * 10.0F)))
                    : 0x8000U;
        return true;
    case 1:
        value = sensorHealthy
                    ? static_cast<uint16_t>(roundf(latestHumidity * 10.0F))
                    : 0x8000U;
        return true;
    case 2:
        value = static_cast<uint16_t>(
            static_cast<int16_t>(WiFi.status() == WL_CONNECTED
                                     ? WiFi.RSSI()
                                     : 0));
        return true;
    case 3:
        value = static_cast<uint16_t>((uptimeSeconds >> 16U) & 0xFFFFU);
        return true;
    case 4:
        value = static_cast<uint16_t>(uptimeSeconds & 0xFFFFU);
        return true;
    case 5:
        value = 0;
        if (sensorHealthy) {
            value |= 0x0001U;
        }
        if (WiFi.status() == WL_CONNECTED) {
            value |= 0x0002U;
        }
        if (anyAlarmActive()) {
            value |= 0x0004U;
        }
        return true;
    default:
        return false;
    }
}

bool readModbusHoldingRegister(uint16_t address, uint16_t &value)
{
    switch (address) {
    case 0:
        value = static_cast<uint16_t>(
            static_cast<int16_t>(roundf(temperatureAlarmLimit * 10.0F)));
        return true;
    case 1:
        value = static_cast<uint16_t>(roundf(humidityAlarmLimit * 10.0F));
        return true;
    case 2:
        value = static_cast<uint16_t>(currentDisplayPage);
        return true;
    default:
        return false;
    }
}

bool writeModbusCoil(uint16_t address, bool value)
{
    switch (address) {
    case 0:
        applyRelayState(value);
        return true;
    case 1:
        displayAutoRotate = value;
        preferences.putBool("disp_auto", displayAutoRotate);
        lastDisplayRotationTime = millis();
        screenDirty = true;
        return true;
    case 2:
        displayBacklightEnabled = value;
        preferences.putBool("backlight", displayBacklightEnabled);
        applyBacklight();
        screenFrameDirty = true;
        screenDirty = true;
        return true;
    default:
        return false;
    }
}

bool writeModbusHoldingRegister(uint16_t address, uint16_t rawValue)
{
    switch (address) {
    case 0: {
        const int16_t signedValue = static_cast<int16_t>(rawValue);
        if (signedValue < -200 || signedValue > 800) {
            return false;
        }
        temperatureAlarmLimit = signedValue / 10.0F;
        temperatureAlarmActive = false;
        preferences.putFloat("temp_lim", temperatureAlarmLimit);
        updateLocalAlarmState();
        return true;
    }
    case 1:
        if (rawValue > 1000U) {
            return false;
        }
        humidityAlarmLimit = rawValue / 10.0F;
        humidityAlarmActive = false;
        preferences.putFloat("hum_lim", humidityAlarmLimit);
        updateLocalAlarmState();
        return true;
    case 2:
        if (rawValue > 3U) {
            return false;
        }
        if (anyAlarmActive()
            && rawValue != static_cast<uint16_t>(DisplayPage::Alarm)) {
            return false;
        }
        setDisplayPage(static_cast<DisplayPage>(rawValue), true);
        return true;
    default:
        return false;
    }
}

void processModbusReadBits(uint16_t transactionId,
                           uint8_t unitId,
                           uint8_t functionCode,
                           uint16_t startAddress,
                           uint16_t quantity)
{
    if (quantity == 0 || quantity > 2000U) {
        sendModbusException(transactionId, unitId, functionCode, 0x03);
        return;
    }

    const uint16_t maximumAddress = functionCode == 0x01U ? 2U : 3U;
    if (startAddress > maximumAddress
        || static_cast<uint32_t>(startAddress) + quantity
               > static_cast<uint32_t>(maximumAddress) + 1U) {
        sendModbusException(transactionId, unitId, functionCode, 0x02);
        return;
    }

    uint8_t payload[252] = { 0 };
    const uint8_t byteCount = static_cast<uint8_t>((quantity + 7U) / 8U);
    payload[0] = byteCount;

    for (uint16_t offset = 0; offset < quantity; ++offset) {
        bool bitValue = false;
        const bool valid = functionCode == 0x01U
                               ? readModbusCoil(startAddress + offset, bitValue)
                               : readModbusDiscreteInput(startAddress + offset,
                                                        bitValue);
        if (!valid) {
            sendModbusException(transactionId, unitId, functionCode, 0x02);
            return;
        }

        if (bitValue) {
            payload[1U + offset / 8U]
                |= static_cast<uint8_t>(1U << (offset % 8U));
        }
    }

    sendModbusResponse(transactionId,
                       unitId,
                       functionCode,
                       payload,
                       static_cast<size_t>(byteCount) + 1U);
}

void processModbusReadRegisters(uint16_t transactionId,
                                uint8_t unitId,
                                uint8_t functionCode,
                                uint16_t startAddress,
                                uint16_t quantity)
{
    if (quantity == 0 || quantity > 125U) {
        sendModbusException(transactionId, unitId, functionCode, 0x03);
        return;
    }

    const uint16_t maximumAddress = functionCode == 0x03U ? 2U : 5U;
    if (startAddress > maximumAddress
        || static_cast<uint32_t>(startAddress) + quantity
               > static_cast<uint32_t>(maximumAddress) + 1U) {
        sendModbusException(transactionId, unitId, functionCode, 0x02);
        return;
    }

    uint8_t payload[251] = { 0 };
    payload[0] = static_cast<uint8_t>(quantity * 2U);

    for (uint16_t offset = 0; offset < quantity; ++offset) {
        uint16_t registerValue = 0;
        const bool valid = functionCode == 0x03U
                               ? readModbusHoldingRegister(startAddress + offset,
                                                          registerValue)
                               : readModbusInputRegister(startAddress + offset,
                                                        registerValue);
        if (!valid) {
            sendModbusException(transactionId, unitId, functionCode, 0x02);
            return;
        }
        writeModbusWord(payload + 1U + offset * 2U, registerValue);
    }

    sendModbusResponse(transactionId,
                       unitId,
                       functionCode,
                       payload,
                       static_cast<size_t>(payload[0]) + 1U);
}

void processModbusFrame(const uint8_t *frame, size_t frameLength)
{
    if (frameLength < 8U) {
        ++modbusExceptionCount;
        ++protocolErrorCount;
        return;
    }

    const uint16_t transactionId = readModbusWord(frame);
    const uint16_t protocolId = readModbusWord(frame + 2);
    const uint8_t unitId = frame[6];
    const uint8_t functionCode = frame[7];
    const size_t pduLength = frameLength - 7U;

    ++modbusRequestCount;
    lastCommand = "MB_FC" + String(functionCode, HEX);
    screenDirty = true;

    if (protocolId != 0U) {
        sendModbusException(transactionId, unitId, functionCode, 0x01);
        return;
    }

    if (unitId != DeviceConfig::modbusUnitId) {
        sendModbusException(transactionId, unitId, functionCode, 0x0B);
        return;
    }

    if (functionCode >= 0x01U && functionCode <= 0x04U) {
        if (pduLength != 5U) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }

        const uint16_t startAddress = readModbusWord(frame + 8);
        const uint16_t quantity = readModbusWord(frame + 10);

        if (functionCode == 0x01U || functionCode == 0x02U) {
            processModbusReadBits(transactionId,
                                  unitId,
                                  functionCode,
                                  startAddress,
                                  quantity);
        } else {
            processModbusReadRegisters(transactionId,
                                       unitId,
                                       functionCode,
                                       startAddress,
                                       quantity);
        }
        return;
    }

    if (functionCode == 0x05U) {
        if (pduLength != 5U) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }

        const uint16_t address = readModbusWord(frame + 8);
        const uint16_t rawValue = readModbusWord(frame + 10);
        if (address > 2U) {
            sendModbusException(transactionId, unitId, functionCode, 0x02);
            return;
        }
        if (rawValue != 0xFF00U && rawValue != 0x0000U) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }
        if (!writeModbusCoil(address, rawValue == 0xFF00U)) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }

        sendModbusResponse(transactionId,
                           unitId,
                           functionCode,
                           frame + 8,
                           4U);
        return;
    }

    if (functionCode == 0x06U) {
        if (pduLength != 5U) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }

        const uint16_t address = readModbusWord(frame + 8);
        const uint16_t rawValue = readModbusWord(frame + 10);
        if (address > 2U) {
            sendModbusException(transactionId, unitId, functionCode, 0x02);
            return;
        }
        if (!writeModbusHoldingRegister(address, rawValue)) {
            sendModbusException(transactionId, unitId, functionCode, 0x03);
            return;
        }

        sendModbusResponse(transactionId,
                           unitId,
                           functionCode,
                           frame + 8,
                           4U);
        return;
    }

    sendModbusException(transactionId, unitId, functionCode, 0x01);
}

void stopModbusClient()
{
    if (modbusClient) {
        modbusClient.stop();
    }
    modbusReceiveLength = 0;
    screenDirty = true;
}

void acceptModbusClient()
{
    if (WiFi.status() != WL_CONNECTED || !modbusServerStarted) {
        return;
    }

    if (modbusClient && modbusClient.connected()) {
        return;
    }

    WiFiClient candidate = modbusServer.available();
    if (!candidate) {
        return;
    }

    stopModbusClient();
    modbusClient = candidate;
    modbusClient.setNoDelay(true);
    modbusReceiveLength = 0;
    ++modbusClientConnectionCount;
    sendSerialLine("EVENT:MODBUS_CLIENT_CONNECTED;REMOTE="
                   + modbusClient.remoteIP().toString()
                   + ";PORT=" + String(DeviceConfig::modbusTcpPort)
                   + ";UNIT=" + String(DeviceConfig::modbusUnitId));
    screenDirty = true;
}

void readModbusRequests()
{
    if (!modbusClient || !modbusClient.connected()) {
        return;
    }

    while (modbusClient.available() > 0) {
        if (modbusReceiveLength >= sizeof(modbusReceiveBuffer)) {
            ++modbusExceptionCount;
            ++protocolErrorCount;
            sendSerialLine("MODBUS:ERROR;REASON=FRAME_TOO_LARGE");
            stopModbusClient();
            return;
        }

        modbusReceiveBuffer[modbusReceiveLength++] =
            static_cast<uint8_t>(modbusClient.read());
    }

    while (modbusReceiveLength >= 7U) {
        const uint16_t lengthField = readModbusWord(modbusReceiveBuffer + 4);
        if (lengthField < 2U
            || static_cast<size_t>(lengthField) + 6U
                   > sizeof(modbusReceiveBuffer)) {
            ++modbusExceptionCount;
            ++protocolErrorCount;
            sendSerialLine("MODBUS:ERROR;REASON=INVALID_MBAP_LENGTH");
            stopModbusClient();
            return;
        }

        const size_t completeFrameLength =
            static_cast<size_t>(lengthField) + 6U;
        if (modbusReceiveLength < completeFrameLength) {
            return;
        }

        processModbusFrame(modbusReceiveBuffer, completeFrameLength);

        const size_t remainingLength =
            modbusReceiveLength - completeFrameLength;
        if (remainingLength > 0U) {
            memmove(modbusReceiveBuffer,
                    modbusReceiveBuffer + completeFrameLength,
                    remainingLength);
        }
        modbusReceiveLength = remainingLength;
    }
}

String deviceIdentifier()
{
    const uint64_t chipId = ESP.getEfuseMac();
    char identifier[17];
    snprintf(identifier,
             sizeof(identifier),
             "%04X%08X",
             static_cast<uint16_t>(chipId >> 32),
             static_cast<uint32_t>(chipId));
    return String(identifier);
}

String deviceDisplayName()
{
    const String identifier = deviceIdentifier();
    return "EdgeLink-" + identifier.substring(identifier.length() - 4);
}

String udpFieldValue(const String &line, const String &key)
{
    const String marker = key + "=";
    const int markerIndex = line.indexOf(marker);
    if (markerIndex < 0) {
        return "";
    }

    const int valueStart = markerIndex + marker.length();
    const int separatorIndex = line.indexOf(';', valueStart);
    if (separatorIndex < 0) {
        return line.substring(valueStart);
    }
    return line.substring(valueStart, separatorIndex);
}

void sendUdpLine(const IPAddress &remoteIp,
                 uint16_t remotePort,
                 const String &line)
{
    if (!udpServiceStarted) {
        return;
    }

    udpSocket.beginPacket(remoteIp, remotePort);
    udpSocket.print(line);
    udpSocket.endPacket();
    ++transmittedLineCount;
    screenDirty = true;
}

void stopUdpService()
{
    if (!udpServiceStarted) {
        return;
    }

    udpSocket.stop();
    udpServiceStarted = false;
    screenDirty = true;
}

void startUdpService()
{
    if (udpServiceStarted || WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (udpSocket.begin(DeviceConfig::udpPort) == 1) {
        udpServiceStarted = true;
        sendSerialLine("EVENT:UDP_STARTED;PORT=" + String(DeviceConfig::udpPort));
        screenDirty = true;
        return;
    }

    ++protocolErrorCount;
    sendSerialLine("UDP:ERROR;REASON=BIND_FAILED;PORT="
                   + String(DeviceConfig::udpPort));
}

String udpDeviceAnnouncement()
{
    return "EDGELINK_DEVICE;ID=" + deviceIdentifier()
           + ";NAME=" + deviceDisplayName()
           + ";IP=" + WiFi.localIP().toString()
           + ";TCP_PORT=" + String(DeviceConfig::tcpPort)
           + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
           + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
           + ";UDP_PORT=" + String(DeviceConfig::udpPort)
           + ";RSSI=" + String(WiFi.RSSI())
           + ";VERSION=1.6.0;UPTIME=" + String(millis());
}

void publishUdpSensorSnapshot(const IPAddress &remoteIp, uint16_t remotePort)
{
    float temperature = 0.0F;
    float humidity = 0.0F;

    if (!readSensor(temperature, humidity)) {
        sendUdpLine(remoteIp,
                    remotePort,
                    "EDGELINK_SENSOR_ERROR;REASON=READ_FAILED;UPTIME="
                        + String(millis()));
        return;
    }

    sendUdpLine(remoteIp,
                remotePort,
                "EDGELINK_SENSOR;TEMP=" + String(temperature, 1)
                    + ";HUM=" + String(humidity, 1)
                    + ";UPTIME=" + String(millis()));
}

void processUdpDatagrams()
{
    if (!udpServiceStarted) {
        return;
    }

    int packetSize = udpSocket.parsePacket();
    while (packetSize > 0) {
        ++udpPacketCount;
        lastCommand = "UDP_PACKET";

        char packetBuffer[513];
        const int maximumReadable = min(packetSize, 512);
        const int bytesRead = udpSocket.read(packetBuffer, maximumReadable);
        if (bytesRead > 0) {
            packetBuffer[bytesRead] = '\0';
            String command(packetBuffer);
            command.trim();
            lastCommand = command;

            const IPAddress remoteIp = udpSocket.remoteIP();
            const uint16_t remotePort = udpSocket.remotePort();

            if (command.startsWith("EDGELINK_DISCOVER")) {
                sendUdpLine(remoteIp, remotePort, udpDeviceAnnouncement());
            } else if (command.startsWith("EDGELINK_PING")) {
                const String token = udpFieldValue(command, "TOKEN");
                sendUdpLine(remoteIp,
                            remotePort,
                            "EDGELINK_PONG;TOKEN=" + token
                                + ";UPTIME=" + String(millis()));
            } else if (command == "EDGELINK_SENSOR_REQUEST") {
                publishUdpSensorSnapshot(remoteIp, remotePort);
            } else {
                ++protocolErrorCount;
                sendUdpLine(remoteIp,
                            remotePort,
                            "EDGELINK_ERROR;REASON=UNKNOWN_COMMAND");
            }
        }

        screenDirty = true;
        packetSize = udpSocket.parsePacket();
    }
}

void startWifiConnection(const String &ssid,
                         const String &password,
                         bool saveCredentials)
{
    if (ssid.length() == 0) {
        sendSerialLine("WIFI:ERROR;REASON=EMPTY_SSID;TCP_PORT="
                       + String(DeviceConfig::tcpPort));
        return;
    }

    pendingWifiSsid = ssid;
    pendingWifiPassword = password;

    if (saveCredentials) {
        preferences.putString("ssid", pendingWifiSsid);
        preferences.putString("password", pendingWifiPassword);
    }

    ++wifiConnectionAttemptCount;
    stopTcpClient();
    stopUdpService();
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.begin(pendingWifiSsid.c_str(), pendingWifiPassword.c_str());

    wifiConnecting = true;
    wifiConnectedAnnounced = false;
    wifiConnectStartedAt = millis();
    sendSerialLine("WIFI:CONNECTING;SSID=" + pendingWifiSsid
                   + ";TCP_PORT=" + String(DeviceConfig::tcpPort)
                   + ";UDP_PORT=" + String(DeviceConfig::udpPort));
    screenDirty = true;
}

void handleWifiCredentialCommand(const String &rawCommand)
{
    if (rawCommand.startsWith("WIFI_SSID:")) {
        pendingWifiSsid = rawCommand.substring(String("WIFI_SSID:").length());
        pendingWifiSsid.trim();
        sendSerialLine("WIFI:CONFIG;FIELD=SSID;RESULT=OK");
        return;
    }

    if (rawCommand.startsWith("WIFI_PASSWORD:")) {
        pendingWifiPassword = rawCommand.substring(String("WIFI_PASSWORD:").length());
        sendSerialLine("WIFI:CONFIG;FIELD=PASSWORD;RESULT=OK");
    }
}

bool handleDisplayCommand(const String &rawCommand,
                          CommandChannel channel)
{
    if (rawCommand == "DISPLAY_STATUS") {
        sendLine(channel, displayStatusLine());
        return true;
    }

    if (rawCommand.startsWith("DISPLAY_PAGE:")) {
        DisplayPage requestedPage;
        const String pageValue =
            rawCommand.substring(String("DISPLAY_PAGE:").length());

        if (!parseDisplayPage(pageValue, requestedPage)) {
            ++protocolErrorCount;
            sendLine(channel, "DISPLAY:ERROR;REASON=INVALID_PAGE");
            return true;
        }

        if (anyAlarmActive() && requestedPage != DisplayPage::Alarm) {
            sendLine(channel,
                     "DISPLAY:LOCKED;REASON=ACTIVE_ALARM;PAGE=ALARM");
            return true;
        }

        setDisplayPage(requestedPage, true);
        sendLine(channel, displayStatusLine());
        return true;
    }

    if (rawCommand.startsWith("DISPLAY_AUTO:")) {
        String value =
            rawCommand.substring(String("DISPLAY_AUTO:").length());
        value.trim();
        value.toUpperCase();

        if (value != "ON" && value != "OFF") {
            ++protocolErrorCount;
            sendLine(channel, "DISPLAY:ERROR;REASON=INVALID_AUTO_VALUE");
            return true;
        }

        displayAutoRotate = value == "ON";
        preferences.putBool("disp_auto", displayAutoRotate);
        lastDisplayRotationTime = millis();
        screenDirty = true;
        sendLine(channel, displayStatusLine());
        return true;
    }

    if (rawCommand.startsWith("DISPLAY_BACKLIGHT:")) {
        String value =
            rawCommand.substring(String("DISPLAY_BACKLIGHT:").length());
        value.trim();
        value.toUpperCase();

        if (value != "ON" && value != "OFF") {
            ++protocolErrorCount;
            sendLine(channel,
                     "DISPLAY:ERROR;REASON=INVALID_BACKLIGHT_VALUE");
            return true;
        }

        displayBacklightEnabled = value == "ON";
        preferences.putBool("backlight", displayBacklightEnabled);
        applyBacklight();
        screenFrameDirty = true;
        screenDirty = true;
        sendLine(channel, displayStatusLine());
        return true;
    }

    return false;
}

bool handleAlarmCommand(const String &rawCommand,
                        CommandChannel channel)
{
    if (rawCommand == "ALARM_STATUS") {
        sendLine(channel, alarmStatusLine());
        return true;
    }

    if (rawCommand.startsWith("ALARM_TEMP:")) {
        float value = 0.0F;
        const String valueText =
            rawCommand.substring(String("ALARM_TEMP:").length());

        if (!parseFloatValue(valueText, value)
            || value < -20.0F || value > 80.0F) {
            ++protocolErrorCount;
            sendLine(channel, "ALARM:ERROR;FIELD=TEMP_LIMIT;REASON=INVALID_VALUE");
            return true;
        }

        temperatureAlarmLimit = value;
        temperatureAlarmActive = false;
        preferences.putFloat("temp_lim", temperatureAlarmLimit);
        updateLocalAlarmState();
        sendLine(channel,
                 "ALARM:CONFIG;FIELD=TEMP_LIMIT;VALUE="
                     + String(temperatureAlarmLimit, 1)
                     + ";RESULT=OK");
        return true;
    }

    if (rawCommand.startsWith("ALARM_HUM:")) {
        float value = 0.0F;
        const String valueText =
            rawCommand.substring(String("ALARM_HUM:").length());

        if (!parseFloatValue(valueText, value)
            || value < 0.0F || value > 100.0F) {
            ++protocolErrorCount;
            sendLine(channel, "ALARM:ERROR;FIELD=HUM_LIMIT;REASON=INVALID_VALUE");
            return true;
        }

        humidityAlarmLimit = value;
        humidityAlarmActive = false;
        preferences.putFloat("hum_lim", humidityAlarmLimit);
        updateLocalAlarmState();
        sendLine(channel,
                 "ALARM:CONFIG;FIELD=HUM_LIMIT;VALUE="
                     + String(humidityAlarmLimit, 1)
                     + ";RESULT=OK");
        return true;
    }

    return false;
}

void handleCommand(const String &rawCommand, CommandChannel channel)
{
    String trimmedCommand = rawCommand;
    trimmedCommand.trim();

    if (trimmedCommand.length() == 0) {
        return;
    }

    if (channel == CommandChannel::Serial) {
        ++serialCommandCount;
    } else {
        ++tcpCommandCount;
    }

    lastCommand = trimmedCommand;
    screenDirty = true;

    if (channel == CommandChannel::Serial
        && (trimmedCommand.startsWith("WIFI_SSID:")
            || trimmedCommand.startsWith("WIFI_PASSWORD:"))) {
        handleWifiCredentialCommand(trimmedCommand);
        return;
    }

    String normalizedRawCommand = trimmedCommand;
    normalizedRawCommand.toUpperCase();

    if (handleDisplayCommand(normalizedRawCommand, channel)
        || handleAlarmCommand(normalizedRawCommand, channel)) {
        return;
    }

    const String command = normalizedRawCommand;

    if (command == "PING") {
        sendLine(channel, "PONG");
        return;
    }

    if (command == "STATUS") {
        String statusLine = "STATUS:ONLINE;SENSOR=DHT11;SENSOR_PIN=GPIO4;RELAY=";
        statusLine += relayEnabled ? "ON" : "OFF";
        statusLine += ";RELAY_PIN=GPIO26;WIFI=";
        statusLine += WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED";
        statusLine += ";TCP_PORT=" + String(DeviceConfig::tcpPort);
        statusLine += ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort);
        statusLine += ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId);
        statusLine += ";UDP_PORT=" + String(DeviceConfig::udpPort);
        statusLine += ";DISPLAY=" + displayPageName(currentDisplayPage);
        statusLine += ";ALARM=";
        statusLine += anyAlarmActive() ? "ACTIVE" : "NORMAL";
        sendLine(channel, statusLine);
        return;
    }

    if (command == "DEVICE_INFO") {
        sendLine(channel,
                 "DEVICE:ESP32-WROOM-32;VERSION:1.6.0;SENSOR=DHT11;ACTUATOR=RELAY;TCP=ENABLED;MODBUS_TCP=ENABLED;MODBUS_PORT=502;MODBUS_UNIT=1;UDP=ENABLED;DISPLAY=ST7789");
        return;
    }

    if (command == "READ_SENSOR") {
        publishSensorReading(channel);
        return;
    }

    if (command == "SENSOR_STREAM_ON") {
        if (channel == CommandChannel::Serial) {
            serialSensorStreamingEnabled = true;
        } else {
            tcpSensorStreamingEnabled = true;
        }
        lastSensorTime = 0;
        sendLine(channel, "SENSOR_STREAM:ON");
        publishSensorReading(channel);
        return;
    }

    if (command == "SENSOR_STREAM_OFF") {
        if (channel == CommandChannel::Serial) {
            serialSensorStreamingEnabled = false;
        } else {
            tcpSensorStreamingEnabled = false;
        }
        sendLine(channel, "SENSOR_STREAM:OFF");
        return;
    }

    if (command == "SENSOR_STREAM_STATUS") {
        const bool streaming = channel == CommandChannel::Serial
                                   ? serialSensorStreamingEnabled
                                   : tcpSensorStreamingEnabled;
        sendLine(channel, streaming ? "SENSOR_STREAM:ON" : "SENSOR_STREAM:OFF");
        return;
    }

    if (command == "RELAY_ON") {
        applyRelayState(true);
        return;
    }

    if (command == "RELAY_OFF") {
        applyRelayState(false);
        return;
    }

    if (command == "RELAY_TOGGLE") {
        applyRelayState(!relayEnabled);
        return;
    }

    if (command == "RELAY_STATUS") {
        sendLine(channel, relayEnabled ? "RELAY:ON" : "RELAY:OFF");
        return;
    }

    if (channel == CommandChannel::Serial && command == "WIFI_CONNECT") {
        startWifiConnection(pendingWifiSsid, pendingWifiPassword, true);
        return;
    }

    if (channel == CommandChannel::Serial && command == "WIFI_STATUS") {
        publishWifiStatus(CommandChannel::Serial);
        return;
    }

    if (channel == CommandChannel::Serial && command == "WIFI_DISCONNECT") {
        stopTcpClient();
        stopModbusClient();
        stopUdpService();
        WiFi.disconnect();
        wifiConnecting = false;
        wifiConnectedAnnounced = false;
        sendSerialLine("WIFI:DISCONNECTED;SSID=" + pendingWifiSsid
                       + ";REASON=USER_REQUEST;TCP_PORT="
                       + String(DeviceConfig::tcpPort)
                       + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
                       + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
                       + ";UDP_PORT=" + String(DeviceConfig::udpPort));
        screenDirty = true;
        return;
    }

    if (channel == CommandChannel::Serial && command == "WIFI_FORGET") {
        stopTcpClient();
        stopModbusClient();
        stopUdpService();
        WiFi.disconnect(true);
        preferences.remove("ssid");
        preferences.remove("password");
        pendingWifiSsid = "";
        pendingWifiPassword = "";
        wifiConnecting = false;
        wifiConnectedAnnounced = false;
        sendSerialLine("WIFI:UNCONFIGURED;TCP_PORT=" + String(DeviceConfig::tcpPort)
                       + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
                       + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
                       + ";UDP_PORT=" + String(DeviceConfig::udpPort));
        screenDirty = true;
        return;
    }

    ++protocolErrorCount;
    sendLine(channel, "ERROR:UNKNOWN_COMMAND");
}

void appendCommandCharacter(char character,
                            String &buffer,
                            CommandChannel channel)
{
    if (character == '\n') {
        handleCommand(buffer, channel);
        buffer = "";
        return;
    }

    if (character != '\r') {
        buffer += character;
    }

    if (buffer.length() > DeviceConfig::maximumCommandLength) {
        buffer = "";
        ++protocolErrorCount;
        sendLine(channel, "ERROR:COMMAND_TOO_LONG");
    }
}

void readSerialCommands()
{
    while (Serial.available() > 0) {
        appendCommandCharacter(static_cast<char>(Serial.read()),
                               serialReceiveBuffer,
                               CommandChannel::Serial);
    }
}

void readTcpCommands()
{
    if (!tcpClient || !tcpClient.connected()) {
        return;
    }

    while (tcpClient.available() > 0) {
        appendCommandCharacter(static_cast<char>(tcpClient.read()),
                               tcpReceiveBuffer,
                               CommandChannel::Tcp);
    }
}

void updateWifiState()
{
    if (WiFi.status() == WL_CONNECTED) {
        wifiConnecting = false;

        if (!tcpServerStarted) {
            tcpServer.begin();
            tcpServer.setNoDelay(true);
            tcpServerStarted = true;
        }

        if (!modbusServerStarted) {
            modbusServer.begin();
            modbusServer.setNoDelay(true);
            modbusServerStarted = true;
            sendSerialLine("EVENT:MODBUS_TCP_STARTED;PORT="
                           + String(DeviceConfig::modbusTcpPort)
                           + ";UNIT=" + String(DeviceConfig::modbusUnitId));
        }

        startUdpService();

        if (!wifiConnectedAnnounced) {
            wifiConnectedAnnounced = true;
            sendSerialLine(wifiStatusLine());
            screenDirty = true;
        }
        return;
    }

    stopUdpService();

    if (!wifiConnecting) {
        return;
    }

    if (millis() - wifiConnectStartedAt < DeviceConfig::wifiConnectTimeoutMs) {
        return;
    }

    wifiConnecting = false;
    wifiConnectedAnnounced = false;
    WiFi.disconnect();
    sendSerialLine("WIFI:DISCONNECTED;SSID=" + pendingWifiSsid
                   + ";REASON=TIMEOUT;TCP_PORT="
                   + String(DeviceConfig::tcpPort)
                   + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
                   + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
                   + ";UDP_PORT=" + String(DeviceConfig::udpPort));
    screenDirty = true;
}

void acceptTcpClient()
{
    if (WiFi.status() != WL_CONNECTED || !tcpServerStarted) {
        return;
    }

    if (tcpClient && tcpClient.connected()) {
        return;
    }

    WiFiClient candidate = tcpServer.available();
    if (!candidate) {
        return;
    }

    stopTcpClient();
    tcpClient = candidate;
    tcpClient.setNoDelay(true);
    tcpReceiveBuffer = "";
    tcpSensorStreamingEnabled = false;
    ++tcpClientConnectionCount;

    sendTcpLine("EVENT:TCP_CONNECTED;DEVICE=ESP32-WROOM-32;VERSION=1.6.0");
    sendTcpLine("HEARTBEAT:ONLINE;UPTIME=" + String(millis()));
    sendTcpLine(displayStatusLine());
    sendTcpLine(alarmStatusLine());
    sendSerialLine("EVENT:TCP_CLIENT_CONNECTED;REMOTE="
                   + tcpClient.remoteIP().toString());
    screenDirty = true;
}

void updateDisplayState()
{
    if (!screenInitialized) {
        return;
    }

    const unsigned long currentTime = millis();

    if (anyAlarmActive()) {
        if (currentDisplayPage != DisplayPage::Alarm) {
            previousNonAlarmPage = currentDisplayPage;
            currentDisplayPage = DisplayPage::Alarm;
            screenFrameDirty = true;
            screenDirty = true;
        }

        if (currentTime - lastAlarmBlinkTime
            >= DeviceConfig::alarmBlinkIntervalMs) {
            lastAlarmBlinkTime = currentTime;
            alarmBlinkState = !alarmBlinkState;
            screenDirty = true;
        }
    } else if (displayAutoRotate
               && currentTime - lastDisplayRotationTime
                      >= DeviceConfig::displayRotationIntervalMs) {
        lastDisplayRotationTime = currentTime;
        currentDisplayPage = nextAutomaticPage(currentDisplayPage);
        previousNonAlarmPage = currentDisplayPage;
        screenFrameDirty = true;
        screenDirty = true;
    }

    if (currentDisplayPage == DisplayPage::Diagnostics
        && currentTime - lastDisplayRefreshTime >= 1000) {
        screenDirty = true;
    }

    if (!screenDirty
        || currentTime - lastDisplayRefreshTime
               < DeviceConfig::displayRefreshIntervalMs) {
        return;
    }

    lastDisplayRefreshTime = currentTime;
    renderDisplay();
}

void setup()
{
    Serial.begin(115200);
    dht.begin();

    pinMode(DeviceConfig::relayPin, OUTPUT);
    const uint8_t relayOffLevel = DeviceConfig::relayActiveHigh ? LOW : HIGH;
    digitalWrite(DeviceConfig::relayPin, relayOffLevel);

    preferences.begin("edgelink", false);
    loadDisplaySettings();
    initializeDisplay();

    pendingWifiSsid = preferences.getString("ssid", "");
    pendingWifiPassword = preferences.getString("password", "");

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    delay(1200);
    sendSerialLine("EVENT:BOOT;DEVICE=ESP32-WROOM-32;FIRMWARE=1.6.0");
    sendSerialLine("EVENT:DISPLAY_READY;TYPE=ST7789;SIZE=240X240");
    sendSerialLine("SENSOR_STREAM:OFF");
    publishRelayState();
    sendSerialLine(displayStatusLine());
    sendSerialLine(alarmStatusLine());

    lastDisplayRotationTime = millis();
    screenFrameDirty = true;
    screenDirty = true;

    if (pendingWifiSsid.length() > 0) {
        startWifiConnection(pendingWifiSsid, pendingWifiPassword, false);
    } else {
        sendSerialLine("WIFI:UNCONFIGURED;TCP_PORT=" + String(DeviceConfig::tcpPort)
                       + ";MODBUS_PORT=" + String(DeviceConfig::modbusTcpPort)
                       + ";MODBUS_UNIT=" + String(DeviceConfig::modbusUnitId)
                       + ";UDP_PORT=" + String(DeviceConfig::udpPort));
    }
}

void loop()
{
    readSerialCommands();
    updateWifiState();
    processUdpDatagrams();
    acceptTcpClient();
    readTcpCommands();
    acceptModbusClient();
    readModbusRequests();

    if (tcpClient && !tcpClient.connected()) {
        stopTcpClient();
        sendSerialLine("EVENT:TCP_CLIENT_DISCONNECTED");
        screenDirty = true;
    }

    if (modbusClient && !modbusClient.connected()) {
        stopModbusClient();
        sendSerialLine("EVENT:MODBUS_CLIENT_DISCONNECTED");
        screenDirty = true;
    }

    const unsigned long currentTime = millis();

    if (currentTime - lastHeartbeatTime >= DeviceConfig::heartbeatIntervalMs) {
        lastHeartbeatTime = currentTime;
        sendSerialLine("HEARTBEAT:ONLINE;UPTIME=" + String(currentTime));
        sendTcpLine("HEARTBEAT:ONLINE;UPTIME=" + String(currentTime));
    }

    if (currentTime - lastSensorTime >= DeviceConfig::sensorIntervalMs) {
        lastSensorTime = currentTime;

        if (serialSensorStreamingEnabled || tcpSensorStreamingEnabled) {
            publishStreamingSensorReading();
        } else {
            sampleSensorForLocalDisplay();
        }
    }

    updateDisplayState();
}
