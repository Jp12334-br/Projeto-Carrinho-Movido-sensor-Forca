#include "BluetoothSerial.h"
#include "esp_arduino_version.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

BluetoothSerial SerialBT;

// MAC do ESP32 transmissor
uint8_t MAC_TRANSMISSOR[6] = {
  0xC8, 0xF0, 0x9E,
  0x04, 0xFD, 0xB2
};

// Pinos da L298N
#define ENA 25
#define IN1 26
#define IN2 27

#define ENB 14
#define IN3 32
#define IN4 33

// Configuracoes do PWM
#define FREQUENCIA_PWM 1000
#define RESOLUCAO_PWM 8

// Referencia e tolerancia
const float FORCA_BASE = 24.0;
const float TOLERANCIA = 10.0;

// Limites de forca recebida
const float LIMITE_PARADO = FORCA_BASE + TOLERANCIA;
const float LIMITE_1 = 50.0;
const float LIMITE_2 = 200.0;
const float LIMITE_3 = 300.0;

// Niveis de PWM
const int PWM_0 = 0;
const int PWM_1 = 50;
const int PWM_2 = 100;
const int PWM_3 = 180;
const int PWM_4 = 255;

// Protecao de comunicacao
const unsigned long TIMEOUT_BLUETOOTH = 500;
const unsigned long INTERVALO_RECONEXAO = 3000;

unsigned long ultimaRecepcao = 0;
unsigned long ultimaTentativa = 0;

bool recebeuDados = false;

// Buffer de recepcao
char buffer[64];
size_t indice = 0;
bool descartarLinha = false;

// Variaveis de controle
float forcaAtual = 0.0;
int pwmAtual = 0;


// ========================================
// CONTROLE DO PWM
// ========================================

void escreverPWM(int pwm) {

  pwm = constrain(pwm, 0, 255);

#if ESP_ARDUINO_VERSION_MAJOR >= 3

  ledcWrite(ENA, pwm);
  ledcWrite(ENB, pwm);

#else

  ledcWrite(0, pwm);
  ledcWrite(1, pwm);

#endif
}


// ========================================
// PARAR MOTORES
// ========================================

void pararMotores() {

  escreverPWM(0);

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  pwmAtual = 0;
}


// ========================================
// CALCULAR NIVEL DE PWM
// ========================================

int calcularPWM(float forca) {

  if (!isfinite(forca) || forca < 0.0) {
    return PWM_0;
  }

  if (forca <= LIMITE_PARADO) {
    return PWM_0;
  }

  if (forca <= LIMITE_1) {
    return PWM_1;
  }

  if (forca <= LIMITE_2) {
    return PWM_2;
  }

  if (forca <= LIMITE_3) {
    return PWM_3;
  }

  return PWM_4;
}


// ========================================
// CONTROLAR MOTORES
// ========================================

void controlarMotores(int pwm) {

  if (pwm <= 0) {
    pararMotores();
    return;
  }

  // Sentido de rotacao do motor A
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  // Sentido de rotacao do motor B
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);

  escreverPWM(pwm);

  pwmAtual = pwm;
}


// ========================================
// IDENTIFICAR NIVEL DE VELOCIDADE
// ========================================

int identificarNivel(int pwm) {

  if (pwm == PWM_0) return 0;
  if (pwm == PWM_1) return 1;
  if (pwm == PWM_2) return 2;
  if (pwm == PWM_3) return 3;

  return 4;
}


// ========================================
// PROCESSAR DADOS RECEBIDOS
// ========================================

void processarDados(const char* dados) {

  // Formato esperado: F,24.052
  if (strncmp(dados, "F,", 2) != 0) {
    pararMotores();
    recebeuDados = false;
    return;
  }

  char* fim;

  float forca = strtof(dados + 2, &fim);

  // Protecao contra dados invalidos
  if (fim == dados + 2 ||
      *fim != '\0' ||
      !isfinite(forca)) {

    pararMotores();
    recebeuDados = false;
    return;
  }

  // Valores negativos viram zero
  if (forca < 0.0) {
    forca = 0.0;
  }

  forcaAtual = forca;

  ultimaRecepcao = millis();
  recebeuDados = true;

  int pwm = calcularPWM(forcaAtual);

  controlarMotores(pwm);

  // Monitor Serial
  Serial.print("Forca: ");
  Serial.print(forcaAtual, 3);

  Serial.print(" N | PWM: ");
  Serial.print(pwmAtual);

  Serial.print(" | Nivel: ");
  Serial.print(identificarNivel(pwmAtual));

  Serial.print(" | Ciclo: ");
  Serial.print((pwmAtual / 255.0) * 100.0, 1);

  Serial.println("%");
}


// ========================================
// CONEXAO BLUETOOTH
// ========================================

void conectarBluetooth() {

  pararMotores();

  recebeuDados = false;
  indice = 0;
  descartarLinha = false;

  Serial.println("Conectando ao transmissor...");

  if (SerialBT.connect(MAC_TRANSMISSOR)) {

    Serial.println("Bluetooth conectado!");
    Serial.println("Aguardando dados de forca...");

  } else {

    Serial.println("Falha na conexao Bluetooth!");
  }

  ultimaTentativa = millis();
}


// ========================================
// SETUP
// ========================================

void setup() {

  Serial.begin(115200);

  // Configuracao dos pinos
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);

  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  digitalWrite(ENA, LOW);
  digitalWrite(ENB, LOW);

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  // Configuracao PWM
#if ESP_ARDUINO_VERSION_MAJOR >= 3

  bool pwmA = ledcAttach(
    ENA,
    FREQUENCIA_PWM,
    RESOLUCAO_PWM
  );

  bool pwmB = ledcAttach(
    ENB,
    FREQUENCIA_PWM,
    RESOLUCAO_PWM
  );

  if (!pwmA || !pwmB) {
    pararMotores();
    Serial.println("Erro ao configurar PWM!");

    while (true) {
      delay(1000);
    }
  }

#else

  ledcSetup(0, FREQUENCIA_PWM, RESOLUCAO_PWM);
  ledcSetup(1, FREQUENCIA_PWM, RESOLUCAO_PWM);

  ledcAttachPin(ENA, 0);
  ledcAttachPin(ENB, 1);

#endif

  pararMotores();

  Serial.println("Inicializando receptor...");

  // Bluetooth em modo mestre
  if (!SerialBT.begin("ESP32_RECEPTOR", true)) {

    Serial.println("Erro ao iniciar Bluetooth!");

    while (true) {
      delay(1000);
    }
  }

  conectarBluetooth();
}


// ========================================
// LOOP PRINCIPAL
// ========================================

void loop() {

  unsigned long agora = millis();

  // Verifica conexao Bluetooth
  if (!SerialBT.connected()) {

    pararMotores();

    recebeuDados = false;
    indice = 0;
    descartarLinha = false;

    if (agora - ultimaTentativa >=
        INTERVALO_RECONEXAO) {

      conectarBluetooth();
    }

    delay(10);
    return;
  }

  // Protecao contra perda de dados
  if (recebeuDados &&
      agora - ultimaRecepcao >= TIMEOUT_BLUETOOTH) {

    pararMotores();

    recebeuDados = false;
    indice = 0;
    descartarLinha = false;

    Serial.println(
      "TIMEOUT: Motores desligados por seguranca!"
    );
  }

  // Recebe dados sem bloquear o programa
  while (SerialBT.available()) {

    char caractere = SerialBT.read();

    if (caractere == '\n') {

      if (!descartarLinha && indice > 0) {

        buffer[indice] = '\0';

        processarDados(buffer);
      }

      indice = 0;
      descartarLinha = false;

    } else if (caractere != '\r') {

      if (!descartarLinha) {

        if (indice < sizeof(buffer) - 1) {

          buffer[indice++] = caractere;

        } else {

          // Protecao contra estouro do buffer
          indice = 0;
          descartarLinha = true;

          pararMotores();
          recebeuDados = false;
        }
      }
    }
  }

  delay(1);
}