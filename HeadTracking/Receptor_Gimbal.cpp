#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <ESP32Servo.h>

// Mude para true SOMENTE se houver uma antena externa conectada no conector u.FL do Receptor
const bool USAR_ANTENA_EXTERNA = true;

// Pinos internos do switch de antena da XIAO ESP32-C6
#define RF_SWITCH_EN_PIN  3  // LOW = liga o switch RF
#define RF_ANT_SELECT_PIN 14 // LOW = interna | HIGH = externa

// Canal fixo (deve ser igual ao Transmissor)
const uint8_t CANAL_ESPNOW = 1;

// Pinos dos servos na XIAO ESP32-C6
const int pinoServoLados = D0;     // GPIO 0
const int pinoServoCimaBaixo = D1; // GPIO 1

Servo servoLados;
Servo servoCimaBaixo;

volatile int anguloLadosAlvo = 90;
volatile int anguloCimaBaixoAlvo = 90;
volatile bool novoPacote = false;
volatile unsigned long totalPacotes = 0;

int ultimoLadosEscrito = 90;
int ultimoCimaBaixoEscrito = 90;

typedef struct struct_message {
  int servoLados;
  int servoCimaBaixo;
} struct_message;

void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  if (len == sizeof(struct_message)) {
    struct_message temp;
    memcpy(&temp, incomingData, sizeof(struct_message));
    anguloLadosAlvo = temp.servoLados;
    anguloCimaBaixoAlvo = temp.servoCimaBaixo;
    novoPacote = true;
    totalPacotes++;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  // 1. Configura o switch de antena da XIAO ESP32-C6
  pinMode(RF_SWITCH_EN_PIN, OUTPUT);
  digitalWrite(RF_SWITCH_EN_PIN, LOW); // Liga o switch RF
  delay(100);
  pinMode(RF_ANT_SELECT_PIN, OUTPUT);
  digitalWrite(RF_ANT_SELECT_PIN, USAR_ANTENA_EXTERNA ? HIGH : LOW);

  // 2. Configura Wi-Fi sem sleep e travado no Canal 1
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(200);

  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(CANAL_ESPNOW, WIFI_SECOND_CHAN_NONE);

  // 3. Configura os servos
  servoLados.setPeriodHertz(50);
  servoCimaBaixo.setPeriodHertz(50);
  servoLados.attach(pinoServoLados, 500, 2400);
  servoCimaBaixo.attach(pinoServoCimaBaixo, 500, 2400);

  servoLados.write(90);
  servoCimaBaixo.write(90);

  Serial.println("\n=== Receptor Headtracker (XIAO ESP32-C6) ===");
  Serial.print("MAC Address desta placa: ");
  Serial.println(WiFi.macAddress());
  Serial.print("Antena selecionada: ");
  Serial.println(USAR_ANTENA_EXTERNA ? "EXTERNA (u.FL)" : "INTERNA (Ceramica)");

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERRO FATAL: Falha ao inicializar ESP-NOW!");
    return;
  }

  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("ESP-NOW ativo no Canal 1! Aguardando pacotes...");
}

void loop() {
  if (novoPacote) {
    novoPacote = false;

    int lados = constrain((int)anguloLadosAlvo, 0, 180);
    int cimaBaixo = constrain((int)anguloCimaBaixoAlvo, 0, 180);

    if (lados != ultimoLadosEscrito) {
      servoLados.write(lados);
      ultimoLadosEscrito = lados;
    }

    if (cimaBaixo != ultimoCimaBaixoEscrito) {
      servoCimaBaixo.write(cimaBaixo);
      ultimoCimaBaixoEscrito = cimaBaixo;
    }
  }

  // Imprime diagnóstico a cada 500 ms sem bloquear o loop
  static unsigned long ultimoPrint = 0;
  if (millis() - ultimoPrint >= 500) {
    ultimoPrint = millis();

    if (Serial && Serial.availableForWrite() >= 64) {
      Serial.print("Pacotes: ");
      Serial.print(totalPacotes);
      Serial.print(" | Lados: ");
      Serial.print(ultimoLadosEscrito);
      Serial.print(" | Cima/Baixo: ");
      Serial.println(ultimoCimaBaixoEscrito);
    }
  }
}