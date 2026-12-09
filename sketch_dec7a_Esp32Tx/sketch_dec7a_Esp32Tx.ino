
#include "BluetoothSerial.h"
#include "HX711.h"
#include "esp_bt_device.h"

BluetoothSerial SerialBT;
HX711 balanca;

// Pinos HX711
#define PINO_DT  4
#define PINO_SCK 5

// Calibracao: substituir pelo valor encontrado
// Unidade: contagens do HX711 por Newton
float FATOR_CALIBRACAO = 1000.0;

// Intervalo entre transmissoes
const unsigned long INTERVALO = 100;

// Controle de tempo
unsigned long ultimoEnvio = 0;

void setup() {

  Serial.begin(115200);

  // Inicializa HX711
  balanca.begin(PINO_DT, PINO_SCK);

  Serial.println("Inicializando transmissor...");

  // Inicializa Bluetooth classico
  if (!SerialBT.begin("ESP32_FORCA")) {
    Serial.println("Erro ao iniciar Bluetooth!");
    while (true) delay(1000);
  }

  // Exibe endereco Bluetooth
  const uint8_t *mac = esp_bt_dev_get_address();

  if (mac != nullptr) {
    Serial.printf(
      "MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
      mac[0], mac[1], mac[2],
      mac[3], mac[4], mac[5]
    );
  }

  // Aguarda o HX711
  if (!balanca.wait_ready_timeout(5000)) {
    Serial.println("ERRO: HX711 nao encontrado!");
    while (true) delay(1000);
  }

  balanca.set_scale(FATOR_CALIBRACAO);

  // IMPORTANTE: iniciar sem carga aplicada
  balanca.tare(20);

  Serial.println("Transmissor pronto!");
  Serial.println("Aguardando conexao Bluetooth...");
}

void loop() {

  unsigned long agora = millis();

  if (agora - ultimoEnvio >= INTERVALO) {

    ultimoEnvio = agora;

    if (balanca.wait_ready_timeout(50)) {

      // Leitura convertida para Newtons
      float forca = balanca.get_units(5);

      // Evita pequenas leituras negativas por ruido
      if (forca < 0 && forca > -0.2) {
        forca = 0;
      }

      // Formato: F,12.34
      if (isfinite(forca)) {

        SerialBT.printf("F,%.3f\n", forca);

        Serial.print("Forca: ");
        Serial.print(forca, 3);
        Serial.println(" N");
      }

    } else {
      Serial.println("ERRO: HX711 sem resposta!");
    }
  }
}
