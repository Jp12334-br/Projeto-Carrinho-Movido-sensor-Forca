#include "BluetoothSerial.h"
#include "HX711.h"
#include "esp_bt_device.h"
#include <math.h>

BluetoothSerial SerialBT;
HX711 balanca;

// Pinos HX711
#define PINO_DT  18
#define PINO_SCK 19

// Contagens do HX711 por Newton
const float FATOR_CALIBRACAO = 1000.0;

// Configuracoes do filtro
const float ALPHA = 0.25;
const float ZONA_MORTA = 0.2;

// Configuracoes de tempo
const unsigned long INTERVALO = 100;
const unsigned long TIMEOUT_HX711 = 1000;

unsigned long ultimoEnvio = 0;
unsigned long ultimaLeitura = 0;

// Controle do sinal
float forcaFiltrada = 0.0;
bool primeiraLeitura = true;
bool novaLeitura = false;
bool falhaSensor = false;

// Controle da tara
const int AMOSTRAS_TARA = 20;

int amostrasColetadas = 0;
int64_t somaTara = 0;
long offset = 0;
bool calibrado = false;

void setup() {

  Serial.begin(115200);

  balanca.begin(PINO_DT, PINO_SCK);

  Serial.println("Inicializando transmissor...");

  // Inicializa Bluetooth
  if (!SerialBT.begin("ESP32_FORCA")) {
    Serial.println("Erro ao iniciar Bluetooth!");

    while (true) {
      delay(1000);
    }
  }

  // Exibe endereco MAC
  const uint8_t *mac = esp_bt_dev_get_address();

  if (mac != nullptr) {
    Serial.printf(
      "MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
      mac[0], mac[1], mac[2],
      mac[3], mac[4], mac[5]
    );
  }

  ultimaLeitura = millis();

  Serial.println("Calibrando HX711...");
  Serial.println("Nao aplique forca durante a tara.");
}

void loop() {

  unsigned long agora = millis();

  // Verifica se existe uma nova amostra
  if (balanca.is_ready()) {

    long leituraBruta = balanca.read();

    ultimaLeitura = millis();

    // Recuperacao automatica
    if (falhaSensor) {
      falhaSensor = false;
      primeiraLeitura = true;

      Serial.println("HX711 reconectado!");
    }

    // Calibracao inicial sem bloquear o loop
    if (!calibrado) {

      somaTara += leituraBruta;
      amostrasColetadas++;

      if (amostrasColetadas >= AMOSTRAS_TARA) {

        offset = somaTara / AMOSTRAS_TARA;
        calibrado = true;

        Serial.println("Calibracao concluida!");
        Serial.println("Transmissor pronto!");
      }

      return;
    }

    // Converte a leitura para Newtons
    float forca =
      (leituraBruta - offset) / FATOR_CALIBRACAO;

    // Protecao contra valores invalidos
    if (!isfinite(forca)) {
      novaLeitura = false;
      return;
    }

    // Valores negativos viram zero
    if (forca < 0.0) {
      forca = 0.0;
      forcaFiltrada = 0.0;
    }

    // Elimina pequenas oscilacoes proximas de zero
    if (forca < ZONA_MORTA) {
      forca = 0.0;
    }

    // Filtro exponencial
    if (primeiraLeitura) {

      forcaFiltrada = forca;
      primeiraLeitura = false;

    } else {

      forcaFiltrada =
        ALPHA * forca +
        (1.0 - ALPHA) * forcaFiltrada;
    }

    // Protecao final
    if (forcaFiltrada < ZONA_MORTA) {
      forcaFiltrada = 0.0;
    }

    novaLeitura = true;
  }

  // Detecta falha real de comunicacao
  agora = millis();

  if (agora - ultimaLeitura >= TIMEOUT_HX711) {

    novaLeitura = false;

    if (!falhaSensor) {

      falhaSensor = true;
      forcaFiltrada = 0.0;

      if (!calibrado) {
        amostrasColetadas = 0;
        somaTara = 0;
      }

      Serial.println("ERRO: HX711 sem resposta!");
    }
  }

  // Transmissao Bluetooth
  if (calibrado &&
      !falhaSensor &&
      novaLeitura &&
      agora - ultimoEnvio >= INTERVALO) {

    ultimoEnvio = agora;
    novaLeitura = false;

    if (SerialBT.hasClient()) {
      SerialBT.printf("F,%.3f\n", forcaFiltrada);
    }

    Serial.print("Forca: ");
    Serial.print(forcaFiltrada, 3);
    Serial.println(" N");
  }

  delay(1);
}