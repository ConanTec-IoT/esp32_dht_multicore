#include <Arduino.h>
#include <WiFi.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>

// ==== Definições de pinos ====
#define DHTPIN 4
#define DHTTYPE DHT22
#define killPin 5
DHT_Unified dht(DHTPIN, DHTTYPE);

// ==== Configurações Wi-Fi / TCP ====
const char* ssid = "XXXXXX";
const char* password = "XXXXXXX";
const char* tcpServer = "myserver.com";
const int tcpPort = 99999;
WiFiClient client;

// ==== Variáveis globais ====
volatile float temperatura = 0.0;
volatile float umidade = 0.0;

int g_count = 0;

SemaphoreHandle_t xMutex;  // Mutex para acesso seguro
char g_json[100];


void killme(){
    digitalWrite(5, HIGH);
}

// ==== Função de reconexão TCP ====
void reconnectTCP() {
  if (!client.connected()) {
    Serial.println("-----> Tentando conectar ao servidor TCP...");
    if (client.connect(tcpServer, tcpPort)) {
      Serial.println("Conectado ao servidor TCP!");
    } else {
      Serial.println("XXXX Falha ao conectar, tentando novamente em 2s... XXXX");
      delay(2000);
    }
  }
}

// ==== Task 1 (Core 0): Comunicação Wi-Fi/TCP ====
void TaskComunicacao(void* pvParameters) {
  Serial.println("[TaskComunicacao] Inicializando Wi-Fi...");
  WiFi.begin(ssid, password);
  Serial.print("Conectando ao WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(500 / portTICK_PERIOD_MS);
    Serial.print(".");
  }

  Serial.println("\nWiFi conectado!");
  Serial.print("IP local: ");
  Serial.println(WiFi.localIP());

  reconnectTCP();

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("!!!! WiFi desconectado. Reconectando... !!!!");
      WiFi.reconnect();
      vTaskDelay(2000 / portTICK_PERIOD_MS);
      continue;
    }

    if (!client.connected()) {
      reconnectTCP();
      vTaskDelay(2000 / portTICK_PERIOD_MS);
      continue;
    }

    if (g_count++ >= 10){
       killme();
    }

    vTaskDelay(1000 / portTICK_PERIOD_MS);  // Envia a cada 1s
    
    if(temperatura == 0.0){
      continue;
    }

    // Acesso seguro aos dados
    if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
      sprintf(g_json, "{\"temperatura\":%.2f,\"umidade\":%.2f}", temperatura, umidade);
      xSemaphoreGive(xMutex);
    }

    client.println(g_json);
    Serial.println(g_json);

    delay(3000);

    killme();
  }
}

// ==== Task 2 (Core 1): Leituras do DHT ====
void TaskLeituras(void* pvParameters) {
  sensors_event_t event;

  for (;;) {
    // Leitura da temperatura
    dht.temperature().getEvent(&event);
    if (!isnan(event.temperature)) {
      if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
        temperatura = event.temperature;
        xSemaphoreGive(xMutex);
      }
    }
    else{
      temperatura = 0.0;
    }

    // Leitura da umidade
    dht.humidity().getEvent(&event);
    if (!isnan(event.relative_humidity)) {
      if (xSemaphoreTake(xMutex, portMAX_DELAY)) {
        umidade = event.relative_humidity;
        xSemaphoreGive(xMutex);
      }
    }
    else{
      umidade = 0.0;
    }

    // Exibe localmente
    Serial.print(F("Temperatura: "));
    Serial.print(temperatura);
    Serial.print(F(" °C | Umidade: "));
    Serial.print(umidade);
    Serial.println(F(" %"));

    vTaskDelay(2000 / portTICK_PERIOD_MS);  // Taxa de leitura (2s)
  }
}

void setup() {
  Serial.begin(115200);

  dht.begin();
  Serial.println(F("DHT22 inicializado!"));

  pinMode(killPin, OUTPUT);

  xMutex = xSemaphoreCreateMutex();

  // Cria as duas tasks
  xTaskCreatePinnedToCore(TaskComunicacao, "TaskComunicacao", 4096, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(TaskLeituras, "TaskLeituras", 4096, NULL, 1, NULL, 1);
}

void loop() {
  // Loop vazio — tudo é feito nas tasks
}