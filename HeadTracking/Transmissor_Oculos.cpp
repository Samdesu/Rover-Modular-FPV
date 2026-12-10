#include <Wire.h>
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

#define MPU_ADDR 0x68

// Pinos na Seeed Studio XIAO ESP32-C6
#define SDA_PIN D4   // GPIO 22
#define SCL_PIN D5   // GPIO 23
#define BOTAO_PIN D3 // GPIO 21

// Pinos internos do switch de antena da XIAO ESP32-C6
#define RF_SWITCH_EN_PIN  3  // LOW = liga o switch RF
#define RF_ANT_SELECT_PIN 14 // LOW = antena interna cerâmica | HIGH = antena externa u.FL

// Canal fixo compartilhado entre Transmissor e Receptor
const uint8_t CANAL_ESPNOW = 1;

// MAC Address da XIAO Receptora (deve ser alterado para o endereço real da placa Receptora)
uint8_t broadcastAddress[] = {0x58, 0xE6, 0xC5, 0x15, 0x72, 0x68};

// true = giro horizontal do pescoço (Yaw) | false = inclinação lateral (Roll)
const bool USAR_GIRO_YAW_LADOS = true;

// --- VARIÁVEIS DO SENSOR ---
float accX = 0.0, accY = 0.0, accZ = 0.0;
float gyrX = 0.0, gyrY = 0.0, gyrZ = 0.0;

float gyroOffsetX = 0.0, gyroOffsetY = 0.0, gyroOffsetZ = 0.0;
float zeroAnguloLados = 0.0;
float zeroAnguloCimaBaixo = 0.0;

float anguloLadosReal = 0.0;
float anguloCimaBaixoReal = 0.0;

int servoLadosAngulo = 90;
int servoCimaBaixoAngulo = 90;

const float limiteMovimentoCabeca = 45.0;
const float DEADBAND_GIRO_Z = 0.35;

unsigned long ultimoTempoLoop = 0;

// --- VARIÁVEIS DO BOTÃO (DEBOUNCE + 2 SEGUNDOS) ---
const unsigned long TEMPO_DEBOUNCE = 50;
const unsigned long TEMPO_PRESSIONADO = 2000;

int ultimaLeituraBotao = HIGH;
int estadoEstavelBotao = HIGH;
unsigned long ultimoTempoDebounce = 0;
unsigned long tempoInicioPressao = 0;
bool resetJaExecutado = false;

// --- DIAGNÓSTICO ESP-NOW ---
volatile unsigned long pacotesOK = 0;
volatile unsigned long pacotesFalha = 0;

// --- ESTRUTURA ESP-NOW (IDÊNTICA AO RECEPTOR: 8 BYTES) ---
typedef struct struct_message {
  int servoLados;
  int servoCimaBaixo;
} struct_message;

struct_message pacoteDados;
esp_now_peer_info_t peerInfo;

// Protótipos
void configurarAntenaInterna();
void verificarBotaoReset();
bool lerSensoresMPU();
void atualizarMovimento(float dt);
void converterParaServo();
void calibrarPontoZero();
void imprimirDados();

// Callback de status de envio (Core 3.3.x)
void OnDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  if (status == ESP_NOW_SEND_SUCCESS) {
    pacotesOK++;
  } else {
    pacotesFalha++;
  }
}

void configurarAntenaInterna() {
  pinMode(RF_SWITCH_EN_PIN, OUTPUT);
  digitalWrite(RF_SWITCH_EN_PIN, LOW); // Habilita o switch de RF
  delay(100);
  pinMode(RF_ANT_SELECT_PIN, OUTPUT);
  digitalWrite(RF_ANT_SELECT_PIN, LOW); // Seleciona antena cerâmica onboard
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  // 1. Ativa a antena interna da XIAO C6 antes de ligar o Wi-Fi
  configurarAntenaInterna();

  pinMode(BOTAO_PIN, INPUT_PULLUP);

  // 2. Inicializa I2C com timeout para evitar travamentos
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(50);

  // Acorda o MPU6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  Wire.endTransmission(true);

  // Ativa DLPF interno (44 Hz)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1A);
  Wire.write(0x03);
  Wire.endTransmission(true);

  // Escala do giroscópio em +/- 250 graus/s
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1B);
  Wire.write(0x00);
  Wire.endTransmission(true);

  delay(500);

  Serial.println("Calibrando Ponto Zero... Mantenha o oculos parado!");
  calibrarPontoZero();

  // 3. Configura Wi-Fi em STA, sem sleep e travado no Canal 1
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(200);

  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(CANAL_ESPNOW, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERRO FATAL: Falha ao iniciar ESP-NOW!");
    return;
  }

  esp_now_register_send_cb(OnDataSent);

  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = CANAL_ESPNOW;
  peerInfo.ifidx = WIFI_IF_STA;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERRO FATAL: Falha ao adicionar Peer Receptor!");
    return;
  }

  ultimoTempoLoop = micros();
  Serial.println("Transmissor iniciado (Antena Interna + Canal 1)!");
}

void loop() {
  verificarBotaoReset();

  unsigned long agoraMicros = micros();
  float dt = (agoraMicros - ultimoTempoLoop) / 1000000.0f;
  ultimoTempoLoop = agoraMicros;

  // Evita salto angular caso haja algum atraso pontual
  if (dt <= 0.0f || dt > 0.2f) {
    dt = 0.02f;
  }

  if (lerSensoresMPU()) {
    atualizarMovimento(dt);
    converterParaServo();
  }

  // Envia pacote a cada 20 ms (~50 Hz) sem travar o loop
  static unsigned long ultimoEnvio = 0;
  if (millis() - ultimoEnvio >= 20) {
    ultimoEnvio = millis();

    pacoteDados.servoLados = servoLadosAngulo;
    pacoteDados.servoCimaBaixo = servoCimaBaixoAngulo;
    esp_now_send(broadcastAddress, (uint8_t *)&pacoteDados, sizeof(pacoteDados));
  }

  // Imprime diagnóstico apenas a cada 500 ms (evita travar USB CDC)
  static unsigned long ultimoPrint = 0;
  if (millis() - ultimoPrint >= 500) {
    ultimoPrint = millis();
    imprimirDados();
  }

  delay(5);
}

bool lerSensoresMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  uint8_t recebidos = Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14, (uint8_t)true);
  if (recebidos < 14 || Wire.available() < 14) {
    return false;
  }

  int16_t rawAccX = Wire.read() << 8 | Wire.read();
  int16_t rawAccY = Wire.read() << 8 | Wire.read();
  int16_t rawAccZ = Wire.read() << 8 | Wire.read();
  Wire.read(); Wire.read(); // Temperatura
  int16_t rawGyrX = Wire.read() << 8 | Wire.read();
  int16_t rawGyrY = Wire.read() << 8 | Wire.read();
  int16_t rawGyrZ = Wire.read() << 8 | Wire.read();

  accX = (float)rawAccX / 16384.0f;
  accY = (float)rawAccY / 16384.0f;
  accZ = (float)rawAccZ / 16384.0f;

  gyrX = ((float)rawGyrX / 131.0f) - gyroOffsetX;
  gyrY = ((float)rawGyrY / 131.0f) - gyroOffsetY;
  gyrZ = ((float)rawGyrZ / 131.0f) - gyroOffsetZ;

  return true;
}

void atualizarMovimento(float dt) {
  float accAnguloCimaBaixo = (atan2(-accX, sqrt(accY * accY + accZ * accZ)) * 180.0f / PI) - zeroAnguloCimaBaixo;
  float accAnguloLados     = (atan2(accY, sqrt(accX * accX + accZ * accZ)) * 180.0f / PI) - zeroAnguloLados;

  anguloCimaBaixoReal = 0.96f * (anguloCimaBaixoReal + gyrY * dt) + 0.04f * accAnguloCimaBaixo;

  if (USAR_GIRO_YAW_LADOS) {
    float velYaw = (fabs(gyrZ) > DEADBAND_GIRO_Z) ? gyrZ : 0.0f;
    anguloLadosReal += velYaw * dt;
  } else {
    anguloLadosReal = 0.96f * (anguloLadosReal + gyrX * dt) + 0.04f * accAnguloLados;
  }
}

void converterParaServo() {
  if (isnan(anguloLadosReal) || isnan(anguloCimaBaixoReal)) return;

  float servoLadosFloat     = 90.0f + (anguloLadosReal / limiteMovimentoCabeca) * 90.0f;
  float servoCimaBaixoFloat = 90.0f + (anguloCimaBaixoReal / limiteMovimentoCabeca) * 90.0f;

  servoLadosFloat     = constrain(servoLadosFloat, 0.0f, 180.0f);
  servoCimaBaixoFloat = constrain(servoCimaBaixoFloat, 0.0f, 180.0f);

  servoLadosAngulo     = (int)round(servoLadosFloat);
  servoCimaBaixoAngulo = (int)round(servoCimaBaixoFloat);
}

void calibrarPontoZero() {
  const int amostras = 400;
  int validas = 0;
  float somaGyrX = 0.0f, somaGyrY = 0.0f, somaGyrZ = 0.0f;
  float somaAngLados = 0.0f, somaAngCimaBaixo = 0.0f;

  for (int i = 0; i < amostras; i++) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14, (uint8_t)true) == 14) {
      int16_t rAx = Wire.read() << 8 | Wire.read();
      int16_t rAy = Wire.read() << 8 | Wire.read();
      int16_t rAz = Wire.read() << 8 | Wire.read();
      Wire.read(); Wire.read();
      int16_t rGx = Wire.read() << 8 | Wire.read();
      int16_t rGy = Wire.read() << 8 | Wire.read();
      int16_t rGz = Wire.read() << 8 | Wire.read();

      float ax = (float)rAx / 16384.0f;
      float ay = (float)rAy / 16384.0f;
      float az = (float)rAz / 16384.0f;

      somaGyrX += (float)rGx / 131.0f;
      somaGyrY += (float)rGy / 131.0f;
      somaGyrZ += (float)rGz / 131.0f;

      somaAngCimaBaixo += atan2(-ax, sqrt(ay * ay + az * az)) * 180.0f / PI;
      somaAngLados     += atan2(ay, sqrt(ax * ax + az * az)) * 180.0f / PI;
      validas++;
    }
    delay(3);
  }

  if (validas > 0) {
    gyroOffsetX = somaGyrX / validas;
    gyroOffsetY = somaGyrY / validas;
    gyroOffsetZ = somaGyrZ / validas;
    zeroAnguloCimaBaixo = somaAngCimaBaixo / validas;
    zeroAnguloLados     = somaAngLados / validas;
  }

  anguloLadosReal = 0.0f;
  anguloCimaBaixoReal = 0.0f;
  ultimoTempoLoop = micros();

  if (Serial && Serial.availableForWrite() > 32) {
    Serial.print("Calibracao concluida! Amostras validas: ");
    Serial.println(validas);
  }
}

void verificarBotaoReset() {
  int leituraAtual = digitalRead(BOTAO_PIN);
  unsigned long agora = millis();

  if (leituraAtual != ultimaLeituraBotao) {
    ultimoTempoDebounce = agora;
  }

  if ((agora - ultimoTempoDebounce) > TEMPO_DEBOUNCE) {
    if (leituraAtual != estadoEstavelBotao) {
      estadoEstavelBotao = leituraAtual;
      if (estadoEstavelBotao == LOW) {
        tempoInicioPressao = agora;
        resetJaExecutado = false;
      }
    }

    if (estadoEstavelBotao == LOW && !resetJaExecutado) {
      if ((agora - tempoInicioPressao) >= TEMPO_PRESSIONADO) {
        pacoteDados.servoLados = 90;
        pacoteDados.servoCimaBaixo = 90;
        esp_now_send(broadcastAddress, (uint8_t *)&pacoteDados, sizeof(pacoteDados));

        calibrarPontoZero();
        resetJaExecutado = true;
      }
    }
  }
  ultimaLeituraBotao = leituraAtual;
}

void imprimirDados() {
  if (!Serial || Serial.availableForWrite() < 64) return;

  Serial.print("Lados: ");
  Serial.print(servoLadosAngulo);
  Serial.print(" | Cima/Baixo: ");
  Serial.print(servoCimaBaixoAngulo);
  Serial.print(" | Envios OK: ");
  Serial.print(pacotesOK);
  Serial.print(" | Falhas: ");
  Serial.println(pacotesFalha);
}