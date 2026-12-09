
#include "BluetoothSerial.h"

BluetoothSerial SerialBT;

// MAC do ESP32 TRANSMISSOR
// SUBSTITUIR PELO ENDERECO REAL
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

// PWM
#define FREQUENCIA_PWM 1000
#define RESOLUCAO_PWM 8

// Limites de forca
const float LIMITE_1 = 5.0;
const float LIMITE_2 = 10.0;
const float LIMITE_3 = 15.0;

// Limites de PWM
const int PWM_1 = 50;
const int PWM_2 = 100;
const int PWM_3 = 180;
const int PWM_4 = 255;

// Rampa de aceleracao
const int RAMPA_1 = 5;
const int RAMPA_2 = 10;
const int RAMPA_3 = 15;
const int RAMPA_4 = 25;

// Variaveis
float forcaRecebida = 0;

int pwmAtual = 0;
int pwmAlvo = 0;
int nivel = 0;

unsigned long ultimaRecepcao = 0;
unsigned long ultimaRampa = 0;
unsigned long ultimaTentativa = 0;

const unsigned long TIMEOUT_BT = 700;
const unsigned long INTERVALO_RAMPA = 20;
const unsigned long INTERVALO_CONEXAO = 2000;

// =================================================
// CONTROLE DOS MOTORES
// =================================================

void pararMotores() {

  pwmAtual = 0;
  pwmAlvo = 0;

  ledcWrite(ENA, 0);
  ledcWrite(ENB, 0);
}

void motoresFrente(int pwm) {

  // Ambos os motores para frente
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);

  pwm = constrain(pwm, 0, 255);

  ledcWrite(ENA, pwm);
  ledcWrite(ENB, pwm);
}

// =================================================
// IDENTIFICACAO DOS NIVEIS DE FORCA
// =================================================

void calcularNivel() {

  if (forcaRecebida <= 0.2) {

    nivel = 0;
    pwmAlvo = 0;

  }

  else if (forcaRecebida <= LIMITE_1) {

    nivel = 1;
    pwmAlvo = PWM_1;

  }

  else if (forcaRecebida <= LIMITE_2) {

    nivel = 2;
    pwmAlvo = PWM_2;

  }

  else if (forcaRecebida <= LIMITE_3) {

    nivel = 3;
    pwmAlvo = PWM_3;

  }

  else {

    nivel = 4;
    pwmAlvo = PWM_4;

  }
}

// =================================================
// AJUSTE DA ACELERACAO
// =================================================

int obterRampa() {

  switch (nivel) {

    case 1:
      return RAMPA_1;

    case 2:
      return RAMPA_2;

    case 3:
      return RAMPA_3;

    case 4:
      return RAMPA_4;

    default:
      return RAMPA_1;
  }
}

void atualizarPWM() {

  if (millis() - ultimaRampa < INTERVALO_RAMPA) {
    return;
  }

  ultimaRampa = millis();

  int passo = obterRampa();

  if (pwmAtual < pwmAlvo) {

    pwmAtual += passo;

    if (pwmAtual > pwmAlvo) {
      pwmAtual = pwmAlvo;
    }

  }

  else if (pwmAtual > pwmAlvo) {

    pwmAtual -= passo;

    if (pwmAtual < pwmAlvo) {
      pwmAtual = pwmAlvo;
    }

  }

  motoresFrente(pwmAtual);
}

// =================================================
// RECEBIMENTO BLUETOOTH
// =================================================

void receberDados() {

  if (!SerialBT.connected()) {
    return;
  }

  while (SerialBT.available()) {

    String dados = SerialBT.readStringUntil('\n');

    dados.trim();

    if (dados.startsWith("F,")) {

      float valor = dados.substring(2).toFloat();

      // Verifica faixa plausivel
      if (isfinite(valor) && valor >= -0.2 && valor <= 1000.0) {

        forcaRecebida = max(0.0f, valor);

        ultimaRecepcao = millis();

        calcularNivel();

        Serial.print("Forca: ");
        Serial.print(forcaRecebida, 3);

        Serial.print(" N | Nivel: ");
        Serial.print(nivel);

        Serial.print(" | PWM alvo: ");
        Serial.println(pwmAlvo);
      }
    }
  }
}

// =================================================
// CONEXAO BLUETOOTH
// =================================================

void conectarBluetooth() {

  if (SerialBT.connected()) {
    return;
  }

  if (millis() - ultimaTentativa >= INTERVALO_CONEXAO) {

    ultimaTentativa = millis();

    Serial.println("Tentando conectar...");

    if (SerialBT.connect(MAC_TRANSMISSOR)) {
      Serial.println("Bluetooth conectado!");
      ultimaRecepcao = millis();
    }
  }
}

// =================================================
// SETUP
// =================================================

void setup() {

  Serial.begin(115200);

  // Pinos de direcao
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  // Inicializa PWM
  ledcAttach(ENA, FREQUENCIA_PWM, RESOLUCAO_PWM);
  ledcAttach(ENB, FREQUENCIA_PWM, RESOLUCAO_PWM);

  pararMotores();

  // Bluetooth em modo mestre
  SerialBT.begin("ESP32_CARRINHO", true);

  SerialBT.setTimeout(20);

  Serial.println("Sistema receptor iniciado.");
  Serial.println("Motores aguardando dados de forca.");
}

// =================================================
// LOOP PRINCIPAL
// =================================================

void loop() {

  conectarBluetooth();

  receberDados();

  // Verifica perda de comunicacao
  if (!SerialBT.connected() ||
      millis() - ultimaRecepcao > TIMEOUT_BT) {

    forcaRecebida = 0;
    nivel = 0;

    pararMotores();

    return;
  }

  // Atualiza aceleracao
  atualizarPWM();

  // Monitoramento
  static unsigned long ultimoStatus = 0;

  if (millis() - ultimoStatus >= 500) {

    ultimoStatus = millis();

    Serial.print("Nivel: ");
    Serial.print(nivel);

    Serial.print(" | PWM atual: ");
    Serial.println(pwmAtual);
  }
}
