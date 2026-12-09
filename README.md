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
| [Transmissor · TX](sketch_dec7a_Esp32Tx/sketch_dec7a_Esp32Tx.ino) | Faz a tara com 20 amostras, converte as contagens do HX711 em newtons e suaviza a leitura com um filtro exponencial. |
| [Receptor · RX](sketch_dec7b_Esp32Rx/sketch_dec7b_Esp32Rx.ino) | Conecta ao TX pelo endereço Bluetooth, valida a mensagem e aplica o PWM correspondente à faixa de força nos dois motores. |

O TX anuncia o nome `ESP32_FORCA`. Com o RX conectado, envia mensagens como `F,12.340` seguidas de uma quebra de linha. Os envios são espaçados por pelo menos 100 ms e dependem de haver uma amostra nova. Após 1 s sem resposta do HX711, o TX suspende o envio até o sensor voltar a responder. O RX desliga os motores ao perder a conexão, ao detectar dados inválidos ou após 500 ms sem uma nova leitura válida desde a última recepção aceita.

## Esquemático e conexões

![Esquemático com a célula de carga, o HX711 e o ESP32 TX na parte superior, e o ESP32 RX, o L298N, os dois motores e a fonte de 5 V na parte inferior.](circuito/carrinho.svg)

Abra o [projeto KiCad](circuito/carrinho.kicad_pro) para editar o [esquemático](circuito/carrinho.kicad_sch). Mantenha a pasta `circuito` completa para que o editor encontre a biblioteca de símbolos dos módulos.

- Dois ESP32 DevKit com Bluetooth clássico, usando o ESP32 original.
- Uma célula de carga e um módulo HX711.
- Uma ponte H L298N, dois motores DC e uma fonte USB de 5 V com corrente suficiente para a partida dos motores.
- Cabos USB de dados para programar as placas.

Os circuitos TX e RX são independentes e trocam dados por Bluetooth clássico (SPP). Cada circuito tem seu próprio GND de referência.

### Transmissor · Célula de carga, HX711 e ESP32

| HX711 | ESP32 TX |
| --- | --- |
| VCC | 3V3 (3,3 V) |
| GND | GND |
| DT / DOUT | GPIO 18 |
| SCK / CLK | GPIO 19 |

| Fio da célula usada no projeto | HX711 | Função |
| --- | --- | --- |
| Vermelho | E+ | Excitação positiva da ponte resistiva |
| Preto | E− | Excitação negativa da ponte resistiva |
| Verde | A+ | Entrada positiva do sinal diferencial |
| Branco | A− | Entrada negativa do sinal diferencial |

Os terminais B+ e B− ficam livres. As cores são as da célula usada no projeto. Para outro modelo, confira a pinagem do fabricante.

### Receptor · ESP32, L298N e motores

| L298N | ESP32 RX |
| --- | --- |
| ENA | GPIO 25 |
| IN1 | GPIO 26 |
| IN2 | GPIO 27 |
| ENB | GPIO 14 |
| IN3 | GPIO 32 |
| IN4 | GPIO 33 |
| GND | GND |

| Terminal do módulo | Ligação |
| --- | --- |
| +12V (VS) | 5 V da fonte USB para a potência dos motores |
| +5V | 5 V da mesma fonte para a lógica do módulo |
| GND | Negativo da fonte USB e GND do ESP32 RX em comum |
| OUT1 e OUT2 | Motor A |
| OUT3 e OUT4 | Motor B |

Remova os jumpers **ENA**, **ENB** e **5V-EN**. Leve os 5 V e o GND diretamente da fonte ao módulo para evitar que a corrente dos motores passe pelo ESP32. O terminal de potência do módulo vem marcado como **+12V (VS)** e recebe **5 V** nesta montagem. A queda de tensão na ponte H reduz a tensão que chega aos motores, especialmente sob carga. [Datasheet do L298](https://www.st.com/resource/en/datasheet/l298.pdf)

## Como a força é calculada em newtons

1. **Tara.** O TX calcula a média de 20 leituras brutas do HX711 com a célula sem força aplicada. Essa média é o `offset`, medido em contagens.
2. **Conversão.** O TX subtrai a tara da leitura bruta e divide o resultado pelo `FATOR_CALIBRACAO`, em contagens por newton.
3. **Filtragem.** Valores negativos viram zero e zeram o estado do filtro. O firmware também zera valores abaixo de 0,2 N antes e depois do filtro. A primeira leitura inicializa o filtro e as seguintes combinam 25% da leitura nova e 75% do valor filtrado anterior.

```text
offset = soma das 20 leituras sem carga / 20
força (N) = (leitura bruta − offset) / FATOR_CALIBRACAO
força filtrada = 0,25 × força atual + 0,75 × força filtrada anterior
```

Para calibrar, aplique uma força de referência no mesmo sentido usado na montagem. Com uma massa suspensa, a força de referência é o peso, calculado por **F = m × g**, com a massa em quilogramas e **g ≈ 9,81 m/s²**. Uma massa de 1 kg gera cerca de 9,81 N nessa condição.

```text
FATOR_CALIBRACAO = (leitura bruta com carga − offset) / força de referência em N
```

Por exemplo, se a tara for 100 000 contagens e a leitura bruta estabilizar em 109 810 contagens com 1 kg, o fator será `(109810 − 100000) / 9,81 = 1000` contagens por newton. O Monitor Serial da versão atual exibe a força filtrada. Para calibrar usando esse valor, espere a leitura estabilizar e use `fator novo = fator atual × força indicada / força de referência`. O valor inicial `1000.0` é uma configuração do firmware e deve ser ajustado para a célula montada.

## Compilação e teste

1. No Arduino IDE, instale o pacote **esp32 by Espressif Systems** e a biblioteca **HX711** de Bogdan Necula. O RX seleciona no código a API de PWM para o core ESP32 2.x ou 3.x.
2. Abra o sketch TX, selecione **ESP32 Dev Module** e a porta da placa transmissora. Use **Verificar** e depois **Carregar**.
3. Abra o Monitor Serial a **115200 baud** e reinicie o TX com a célula sem carga para fazer a tara. Anote o **MAC Bluetooth** exibido pelo sketch.
4. Calibre `FATOR_CALIBRACAO` com a força de referência e carregue novamente o TX, se o valor mudar.
5. No sketch RX, confira se `MAC_TRANSMISSOR` corresponde ao endereço exibido no Monitor Serial do TX. Grave o RX na outra placa.
6. Faça o primeiro teste com as rodas suspensas. Confira a força, o nível, o PWM e o ciclo de trabalho no Monitor Serial do RX. Desligue o TX e verifique se os motores param.

## Níveis de acionamento

O RX aplica o mesmo PWM de **1 kHz**, com resolução de **8 bits**, em ENA e ENB. Ao receber uma leitura válida, aplica diretamente o PWM da faixa correspondente. Os pinos de direção mantêm os dois motores em avanço quando há acionamento. A faixa de parada vai até `FORCA_BASE + TOLERANCIA`, ou **24 + 10 = 34 N**.

| Força recebida | Nível | PWM (0–255) | Ciclo de trabalho |
| --- | ---: | ---: | ---: |
| Até 34 N | 0 | 0 | 0% |
| Acima de 34 até 50 N | 1 | 50 | 19,6% |
| Acima de 50 até 200 N | 2 | 100 | 39,2% |
| Acima de 200 até 300 N | 3 | 180 | 70,6% |
| Acima de 300 N | 4 | 255 | 100% |

## Diagnóstico

| Mensagem ou sintoma | O que conferir |
| --- | --- |
| `no upload port provided` ou porta indisponível | Selecione a porta da placa em **Ferramentas → Porta**. Feche o Monitor Serial e outros programas que estejam usando essa COM. |
| `Failed to connect` durante a gravação | Confira o cabo USB e a porta. Se necessário, use a velocidade de upload de 115200 e segure **BOOT** enquanto o gravador mostra `Connecting...`. |
| `can't create ... .o` ou `cannot find -l...` com caminho acentuado no Windows | Configure o diretório de dados do Arduino e o cache de compilação em caminhos sem acentos, como `C:\ArduinoData` e `C:\ArduinoBuild\cache`. |
| `ERRO: HX711 sem resposta!` | Confira 3,3 V em VCC, GND comum, DT no GPIO 18 e SCK no GPIO 19. O envio volta quando o sensor responde e a tara inicial está concluída. |
| RX tentando conectar repetidamente | Confira o MAC Bluetooth exibido pelo TX e use placas com Bluetooth clássico. |
