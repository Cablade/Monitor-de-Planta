#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <UniversalTelegramBot.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_GFX.h>
#include <DHT.h>
#include <PubSubClient.h>

// ========= WIFI =========
const char *WIFI_SSID = "Lorenzo";
const char *WIFI_PASS = "RattaoTTV";

// ========= TELEGRAM =========
String BOT_TOKEN = "";
String CHAT_ID = "";
String CHAT_ID_GROUP = "";
WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);
unsigned long lastBotTime = 0;

// ========= MQTT (HiveMQ) =========
const char *MQTT_SERVER = "";
const int MQTT_PORT = ;
const char *MQTT_USER = "";
const char *MQTT_PASSWD = "";

WiFiClientSecure espClient;
PubSubClient mqtt(espClient);

// ========= OLED =========
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ========= SENSORES =========
#define DHTPIN 14
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

#define SOIL_PIN 34
#define LED_GREEN 26
#define LED_YELLOW 33
#define LED_RED 27

float temp = 0, hum = 0, soilPercent = 0;
int soilValue = 0;

bool alerta_enviado = false;

// ========== DISPLAY ==========
void atualizarDisplay()
{
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.println("Monitor Planta");

  display.setCursor(0, 14);
  display.print("Temp: ");
  display.print(temp);
  display.println(" C");

  display.setCursor(0, 26);
  display.print("Umid Ar: ");
  display.print(hum);
  display.println(" %");

  display.setCursor(0, 38);
  display.print("Solo: ");
  display.print(soilPercent);
  display.println(" %");

  display.display();
}

// ========== TELEGRAM STATUS ==========
String gerarStatus()
{
  String m = "🌱 *Status da Planta*\n\n";
  m += "🌡 *Temperatura:* " + String(temp) + " C\n";
  m += "💧 *Umidade do Ar:* " + String(hum) + "%\n";
  m += "🌿 *Umidade do Solo:* " + String(soilPercent) + "%\n\n";

  if (soilPercent < 40)
    m += "⚠️ *ALERTA: Solo Seco!*";
  else if (soilPercent < 70)
    m += "🟡 Solo Moderado";
  else
    m += "🟢 Solo Bom";

  return m;
}

// ========== TELEGRAM COMANDOS ==========
void handleNewMessages(int num)
{
  for (int i = 0; i < num; i++)
  {
    String chat_id = bot.messages[i].chat_id;
    String text = bot.messages[i].text;

    if (text == "/status")
      bot.sendMessage(chat_id, gerarStatus(), "Markdown");
    else
      bot.sendMessage(chat_id, "Comando disponível:\n/status");
  }
}

// ========== MQTT ==========
void mqttReconnect()
{
  while (!mqtt.connected())
  {
    Serial.print("Conectando MQTT...");
    if (mqtt.connect("ESP32_Client", MQTT_USER, MQTT_PASSWD))
    {
      Serial.println(" conectado!");
    }
    else
    {
      Serial.println(" falhou. Tentando novamente...");
      delay(2000);
    }
  }
}

// ========== SETUP ==========
void setup()
{
  Serial.begin(115200);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(SOIL_PIN, INPUT);

  dht.begin();

  // OLED
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setCursor(10, 25);
  display.println("Iniciando...");
  display.display();

  // WIFI
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(400);
  }

  secured_client.setInsecure();
  espClient.setInsecure();

  // MQTT
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
}

// ========== LOOP ==========
void loop()
{

  // --- LEITURA DOS SENSORES ---
  temp = dht.readTemperature();
  hum = dht.readHumidity();
  soilValue = analogRead(SOIL_PIN);

  soilPercent = map(soilValue, 4095, 1200, 0, 100);
  soilPercent = constrain(soilPercent, 0, 100);

  // --- LEDS ---
  if (soilPercent < 40)
  {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_GREEN, LOW);
  }
  else if (soilPercent < 70)
  {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_YELLOW, HIGH);
    digitalWrite(LED_GREEN, LOW);
  }
  else
  {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_GREEN, HIGH);
  }
  atualizarDisplay();

  // --- MQTT ---
  if (!mqtt.connected())
    mqttReconnect();

  mqtt.publish("planta/temperatura", String(temp).c_str());
  mqtt.publish("planta/umidade_ar", String(hum).c_str());
  mqtt.publish("planta/solo", String(soilPercent).c_str());

  // --- ALERTA TELEGRAM ---
  if (soilPercent < 40 && !alerta_enviado)
  {
    bot.sendMessage(CHAT_ID, "⚠️ *ALERTA:* Solo muito seco!", "Markdown");
    bot.sendMessage(CHAT_ID_GROUP, "⚠️ *ALERTA:* Solo muito seco!", "Markdown");
    alerta_enviado = true;
  }
  if (soilPercent >= 40)
    alerta_enviado = false;

  // --- TELEGRAM (COMANDOS) ---
  if (millis() - lastBotTime > 1500)
  {
    int num = bot.getUpdates(bot.last_message_received + 1);
    while (num)
    {
      handleNewMessages(num);
      num = bot.getUpdates(bot.last_message_received + 1);
    }
    lastBotTime = millis();
  }

  delay(2000);
}
