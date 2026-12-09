# Carrinho controlado por sensor de força

Carrinho de dois motores DC que ajusta a potência em função da força aplicada a uma célula de carga. Um ESP32 faz as medições, e outro recebe os dados por Bluetooth clássico e comanda a ponte H.

```mermaid
flowchart LR
    A[Célula de carga] --> B[HX711]
    B --> C[ESP32 transmissor]
    C -->|Bluetooth clássico · SPP| D[ESP32 receptor]
    D -->|PWM e direção| E[Ponte H L298N]
    E --> F[Dois motores DC]
```

## Firmware

| Sketch | Função |
| --- | --- |
| [Transmissor · TX](sketch_dec7a_Esp32Tx/sketch_dec7a_Esp32Tx.ino) | Faz a tara na inicialização, calcula a média de cinco amostras e envia a força em newtons com três casas decimais. |
| [Receptor · RX](sketch_dec7b_Esp32Rx/sketch_dec7b_Esp32Rx.ino) | Conecta ao TX pelo endereço Bluetooth, escolhe um nível de PWM e ajusta a potência dos dois motores em rampa. |

O TX anuncia o nome `ESP32_FORCA` e envia uma linha por leitura, como `F,12.340` seguida de uma quebra de linha. O intervalo configurado é de 100 ms, mas a cadência real depende do tempo de aquisição das cinco amostras. O RX zera o PWM ao detectar desconexão ou quando passam mais de 700 ms sem uma leitura aceita.

## Materiais e conexões

- Dois ESP32 DevKit com Bluetooth clássico, usando o ESP32 original.
- Uma célula de carga e um módulo HX711.
- Uma ponte H L298N, dois motores DC e alimentação adequada aos motores.
- Cabos USB de dados para programar as placas.

### TX · HX711

| HX711 | ESP32 TX |
| --- | --- |
| DT / DOUT | GPIO 4 |
| SCK / CLK | GPIO 5 |
| GND | GND |

Use uma alimentação compatível com o módulo e sinais de 3,3 V no ESP32. Ligue a célula de carga aos terminais de excitação e sinal do HX711 conforme a pinagem da célula.

### RX · L298N

| L298N | ESP32 RX |
| --- | --- |
| ENA | GPIO 25 |
| IN1 | GPIO 26 |
| IN2 | GPIO 27 |
| ENB | GPIO 14 |
| IN3 | GPIO 32 |
| IN4 | GPIO 33 |
| GND | GND |

Remova os jumpers de ENA e ENB, se presentes, para que os pinos recebam o PWM do ESP32. Ligue um motor em OUT1/OUT2 e o outro em OUT3/OUT4. Mantenha o GND do driver em comum com o do RX e use a alimentação do driver para os motores.

## Compilação, calibração e teste

1. No Arduino IDE, instale o pacote **esp32 by Espressif Systems** da série **3.x** e a biblioteca **HX711** de Bogdan Necula. O RX usa a API `ledcAttach` e o Bluetooth clássico vem com o pacote da placa.
2. Abra o sketch TX, selecione **ESP32 Dev Module** e a porta da placa transmissora. Use **Verificar** e depois **Carregar**.
3. Abra o Monitor Serial a **115200 baud** e reinicie o TX com a célula sem carga para fazer a tara. Anote o **MAC Bluetooth** exibido pelo sketch.
4. Aplique uma força conhecida e ajuste `FATOR_CALIBRACAO` no TX. Use o valor atual multiplicado pela razão entre a leitura e a força de referência. Por exemplo, se o TX mostra 12 N para uma força de 10 N, multiplique o fator atual por 1,2. O valor inicial `1000.0` deve ser calibrado para a célula montada.
5. No sketch RX, confira se `MAC_TRANSMISSOR` corresponde ao endereço exibido no Monitor Serial do TX. Grave o RX na outra placa.
6. Faça o primeiro teste com as rodas suspensas. Confira no Monitor Serial do RX a força, o nível e o PWM alvo. Desligue o TX e verifique se os motores param.

## Níveis de acionamento

O RX aplica PWM de 1 kHz, com resolução de 8 bits, nas duas saídas de habilitação. O valor atual se aproxima do alvo em etapas a cada 20 ms.

| Força recebida | Nível | PWM alvo (0–255) |
| --- | ---: | ---: |
| Até 0,2 N | 0 | 0 |
| Acima de 0,2 até 5 N | 1 | 50 |
| Acima de 5 até 10 N | 2 | 100 |
| Acima de 10 até 15 N | 3 | 180 |
| Acima de 15 N | 4 | 255 |

## Diagnóstico

| Mensagem ou sintoma | O que conferir |
| --- | --- |
| `no upload port provided` ou porta indisponível | Selecione a porta da placa em **Ferramentas → Porta**. Feche o Monitor Serial e outros programas que estejam usando essa COM. |
| `Failed to connect` durante a gravação | Confira o cabo USB e a porta. Se necessário, use a velocidade de upload de 115200 e segure **BOOT** enquanto o gravador mostra `Connecting...`. |
| `can't create ... .o` ou `cannot find -l...` com caminho acentuado no Windows | Configure o diretório de dados do Arduino e o cache de compilação em caminhos sem acentos, como `C:\ArduinoData` e `C:\ArduinoBuild\cache`. |
| `ERRO: HX711 nao encontrado!` após reiniciar | Confira a alimentação, o GND comum, DT no GPIO 4 e SCK no GPIO 5. O TX aguarda o HX711 responder antes de fazer a tara e transmitir as leituras. |
| RX tentando conectar repetidamente | Confira o MAC Bluetooth exibido pelo TX e use placas com Bluetooth clássico. |
