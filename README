# Rover_Modular_FPV

Repositório oficial do projeto de extensão e pesquisa desenvolvido no **Instituto Federal de Brasília (IFB) — Campus Taguatinga**.

Este documento serve como guia de configuração (*setup*), descrição da arquitetura de hardware/software e referência dos códigos embarcado e de alto nível utilizados na plataforma.

## Índice

1. [Organização de Pastas e Códigos](#1-organização-de-pastas-e-códigos)

2. [Configurações Necessárias (Raspberry Pi, ESP32 e PlatformIO)](#2-configurações-necessárias-raspberry-pi-esp32-e-platformio)

3. [Compilação e Gravação dos Códigos (PlatformIO e Arduino IDE)](#3-compilação-e-gravação-dos-códigos-platformio-e-arduino-ide)

4. [Arquitetura do Firmware da ESP32-S3](#4-arquitetura-do-firmware-da-esp32-s3)

5. [Subsistema de Visão FPV e Head-Tracking (ESP32-C6 + Modelo 3D)](#5-subsistema-de-visão-fpv-e-head-tracking-esp32-c6--modelo-3d)

6. [Diagrama das Conexões e Placas Perfuradas](#6-diagrama-das-conexões-e-placas-perfuradas)

7. [SDK do LiDAR 360° e Repositório de Referência](#7-sdk-do-lidar-360-e-repositório-de-referência)

## 1. Organização de Pastas e Códigos

O repositório está estruturado no formato de **monorepo** (`Rover-Modular-FPV`), reunindo em um único lugar os códigos embarcados, sistemas de apoio, visualização web e arquivos de configuração do projeto. Na raiz do repositório ficam o `README.md`, o `.gitignore` e quatro diretórios principais separados por responsabilidade:

```text
Rover-Modular-FPV/
├── Firmware_ESP32-S3/
├── HeadTracking/
├── Perifericos_Extras/
├── Web_Server/
├── .gitignore
└── README.md
```

* **`Firmware_ESP32-S3/`**: Projeto estruturado no **PlatformIO** contendo todo o firmware da placa ESP32-S3, responsável pelo controle dos drivers de locomoção, leitura de sensores de baixo nível (como encoders, GPS e matriz de gases), comunicação com o rádio controle e envio de dados/telemetria para a Raspberry Pi.

  * `include/`: Arquivos de cabeçalho (`.h`), incluindo o mapeamento de hardware em `boards/hw_v1.h` e as interfaces dos módulos do sistema.

  * `src/`: Implementações em C++ (`.cpp`) correspondentes aos módulos do firmware e ao ponto de entrada principal em `main.cpp`.

  * `test/`: Testes unitários automatizados para validação da lógica do sistema (como `test_motordriver.cpp` e `test_radiocontroler.cpp`), executados no fluxo de teste/upload do PlatformIO.

  * `platformio.ini`: Arquivo de configuração com os parâmetros de compilação, ambientes, flags e dependências do projeto.

* **`HeadTracking/`**: Reúne os códigos em C++ do subsistema de rastreamento de cabeça (head-tracking), separando o código do transmissor (`Transmissor_Oculos.cpp`, acoplado aos óculos FPV) e o código do receptor (`Receptor_Gimbal.cpp`, responsável pelo controle do gimbal).

* **`Perifericos_Extras/`**: Armazena códigos complementares desenvolvidos especificamente para o rover além dos SDKs base — como o gerador de mapa do LiDAR (`lidar_map_generator v2.cpp`).

* **`Web_Server/`**: Contém a aplicação web servida a partir do *hotspot* criado na Raspberry Pi, englobando o backend em Python (aquisição e controle da câmera térmica, comunicação com a ESP32, supervisão/recuperação da imagem do LiDAR, telemetria e gerenciamento de rede), os arquivos estáticos e templates da interface visual (`modules/`, `static/`, `templates/`, `app.py`) e os arquivos de configuração de rede e parâmetros do servidor (`config.py`, `wifi_config.json`).

## 2. Configurações Necessárias (Raspberry Pi, ESP32 e PlatformIO)

### O que saber antes de reconfigurar o sistema

* **Operação *headless* na Raspberry Pi:** O ambiente é gerenciado via terminal (SSH ou console integrado), sem necessidade de interface gráfica local, priorizando processos em segundo plano, serviços `systemd` e armazenamento/troca leve (incluindo uso de `/dev/shm` para evitar desgaste excessivo de disco/cartão).

* **Padrão de desenvolvimento com PlatformIO:** A maior parte dos códigos embarcados (como o firmware da ESP32-S3) segue o fluxo do **PlatformIO** (com `platformio.ini`, gerenciamento de bibliotecas e testes unitários), reservando a **Arduino IDE** para o subsistema de *HeadTracking*.

* **Atenção ao modelo da Raspberry Pi e alimentação:** Caso seja utilizada Raspberry Pi 5, parâmetros específicos de corrente/EEPROM não se aplicam a placas Raspberry Pi 3B/4B. Em qualquer modelo, a alimentação dos periféricos USB de maior consumo deve ser separada ou regulada com folga para evitar quedas de tensão (*brownouts*) e reinicializações.

### Configuração da Raspberry Pi (Terminal, Rede, USB e Python)

#### Subir e gerenciar o Hotspot (`Rover_AP`) via `nmcli`

1. **Garantir o rádio Wi-Fi desbloqueado e ativo:**

   ```bash
   rfkill unblock wifi
   sudo nmcli radio wifi on
   ```

2. **Criar o perfil do Hotspot (`Rover_AP`) na interface `wlan0` com IP fixo (`10.42.0.1/24`) e compartilhamento DHCP:**

   ```bash
   sudo nmcli connection add type wifi ifname wlan0 con-name Rover_AP autoconnect yes ssid Rover_AP
   sudo nmcli connection modify Rover_AP 802-11-wireless.mode ap 802-11-wireless.band bg
   sudo nmcli connection modify Rover_AP wifi-sec.key-mgmt wpa-psk
   sudo nmcli connection modify Rover_AP wifi-sec.psk "senha_segura123"
   sudo nmcli connection modify Rover_AP ipv4.method shared ipv4.addresses 10.42.0.1/24
   ```

3. **Subir o Hotspot e conferir o endereço IP atribuído:**

   ```bash
   sudo nmcli connection up Rover_AP
   ip a show wlan0
   ```

4. *(Opcional)* **Forçar portal cativo / redirecionamento DNS para `10.42.0.1`:**

   ```bash
   echo "address=/#/10.42.0.1" | sudo tee /etc/NetworkManager/dnsmasq-shared.d/captive.conf
   sudo nmcli connection up Rover_AP
   ```

5. **Alternar temporariamente para uma rede Wi-Fi com internet (para baixar pacotes) e voltar ao Hotspot depois:**

   ```bash
   # Derrubar o Hotspot e desativar autoconnect temporariamente
   sudo nmcli connection down Rover_AP
   sudo nmcli connection modify Rover_AP connection.autoconnect no

   # Escanear e conectar à rede com internet
   sudo nmcli dev wifi rescan
   sudo nmcli dev wifi connect "NOME_DA_REDE" password "SENHA_DA_REDE"
   ping -c 3 google.com

   # Ao terminar os downloads, reativar autoconnect e subir o Hotspot
   sudo nmcli connection modify Rover_AP connection.autoconnect yes
   sudo nmcli connection up Rover_AP
   ```

   *(Nota: no servidor web em `Web_Server/`, a persistência do modo e das credenciais é gerenciada em `wifi_config.json`, com mecanismo de *failsafe* para reativar o Hotspot em caso de falha na conexão cliente.)*

#### Fixar nomes de periféricos USB via `udev`

1. **Listar os dispositivos USB e identificar `idVendor` e `idProduct`:**

   ```bash
   lsusb
   ```

2. **Identificar as interfaces seriais (`ttyUSB*` / `ttyACM*`) e de vídeo (`video*`):**

   ```bash
   ls -l /dev/ttyUSB* /dev/ttyACM* /dev/video*
   v4l2-ctl --list-devices
   for d in /sys/class/video4linux/video*; do echo "$d -> index=$(cat $d/index) | name=$(cat $d/name)"; done
   ```

3. **Criar o arquivo de regras em `/etc/udev/rules.d/` (substitua os valores de `idVendor` e `idProduct` pelos reais do seu hardware):**

   ```bash
   sudo nano /etc/udev/rules.d/99-rover-usb.rules
   ```

   Exemplo de regras com *symlinks* fixos:

   ```udev
   # ESP32-S3 -> /dev/rover_esp32
   SUBSYSTEM=="tty", ATTRS{idVendor}=="303a", ATTRS{idProduct}=="1001", SYMLINK+="rover_esp32", MODE="0666"

   # LiDAR -> /dev/rover_lidar (ou /dev/ldlidar)
   SUBSYSTEM=="tty", ATTRS{idVendor}=="10c4", ATTRS{idProduct}=="ea60", SYMLINK+="rover_lidar", MODE="0666"

   # Câmera térmica -> /dev/rover_thermal (adicione ATTRS{index}=="0" se o dispositivo expuser mais de um nó video*)
   SUBSYSTEM=="video4linux", ATTRS{idVendor}=="0bda", ATTRS{idProduct}=="5830", ATTRS{index}=="0", SYMLINK+="rover_thermal", MODE="0666"
   ```

4. **Recarregar as regras do `udev` e verificar os links criados:**

   ```bash
   sudo udevadm control --reload-rules
   sudo udevadm trigger
   ls -l /dev/rover_*
   ```

#### Dependências Python e pacotes de sistema/compilação

* Instale pacotes do sistema e bibliotecas Python usadas pelo servidor web e processamento de imagem/telemetria (como `python3-flask`, `python3-psutil`, `opencv-python-headless` / `python3-opencv`, `numpy` e `pyserial`).

* Em ambientes *headless* sem servidor gráfico, prefira `opencv-python-headless` para evitar erros de bibliotecas gráficas (como `libGL.so.1`).

* Para compilar códigos nativos em C/C++ na placa (como o gerador de mapa do LiDAR com SDK e OpenCV), instale `build-essential`, `cmake`, `git` e `libopencv-dev`.

### Configuração da ESP32 e PlatformIO

* **Parâmetros no `platformio.ini`:** Defina `platform`, `board` (`esp32-s3-devkitc-1`), `framework = arduino`, velocidades (`monitor_speed` e `upload_speed`), `build_flags` (como `-D CORE_DEBUG_LEVEL=1`, `-D ARDUINO_USB_CDC_ON_BOOT=1` e `-std=gnu++17`, evitando `-D BOARD_HAS_PSRAM` se o módulo não possuir PSRAM física), `monitor_filters` (`esp32_exception_decoder`, `time`) e as dependências em `lib_deps` (`AlfredoCRSF`, `ESP32Encoder`, `Adafruit ADS1X15`, `TinyGPSPlus`).

* **Índice IntelliSense no VS Code:** Caso o arquivo `.vscode/c_cpp_properties.json` apresente inconsistências após mudanças de bibliotecas ou ambientes, ele pode ser recriado pelo PlatformIO (`PlatformIO: Rebuild IntelliSense Index` ou `pio init --ide vscode`) após o *build* das dependências.

* **Acesso serial na Raspberry Pi:** Ao conectar a ESP32-S3 via USB, verifique se ela é exposta como `/dev/ttyACM*` ou `/dev/ttyUSB*` e utilize o *symlink* configurado via `udev` para manter a estabilidade da comunicação.

## 3. Compilação e Gravação dos Códigos (PlatformIO e Arduino IDE)

O fluxo de compilação, gravação e implantação do projeto é dividido conforme a natureza de cada subsistema:

### 1. Firmware da ESP32-S3 (`Firmware_ESP32-S3/` — PlatformIO)

1. Abra a pasta `Firmware_ESP32-S3/` no VS Code com a extensão **PlatformIO IDE** instalada (as dependências listadas em `platformio.ini` são baixadas automaticamente).

2. Execute um *build* padrão e grave o firmware pela porta serial/UART:

   ```bash
   pio run
   pio run -t upload
   ```

   *(Opcionalmente, antes de gravar no hardware, os testes unitários nativos da pasta `test/` podem ser executados no computador com `pio test -e native`.)*

3. Após o *upload*, abra o Monitor Serial (`115200 bps`) para conferir a inicialização dos módulos e a transmissão contínua da telemetria em formato JSON:

   ```bash
   pio device monitor
   ```

### 2. Sistema de Head-Tracking (`HeadTracking/` — Arduino IDE)

Como os códigos do transmissor (`Transmissor_Oculos.cpp`) e do receptor (`Receptor_Gimbal.cpp`) são estruturados de forma monolítica para gravação rápida nas placas dedicadas, eles são compilados diretamente pela **Arduino IDE**:

1. Abra a **Arduino IDE** e crie/cole o código correspondente (`Transmissor_Oculos.cpp` para os óculos FPV ou `Receptor_Gimbal.cpp` para o gimbal do rover).

2. Instale as bibliotecas necessárias pelo Gerenciador de Bibliotecas da IDE (como `MPU6050` by Electronic Cats para o sensor inercial no transmissor e a biblioteca de controle de servos no receptor; `esp_now.h` e `WiFi.h` já acompanham o pacote ESP32).

3. No menu **Ferramentas (Tools)**, selecione a placa ESP32 correspondente (como `ESP32C3 Dev Module` com *USB CDC On Boot: Enabled* no transmissor, ou `XIAO_ESP32C6` no receptor) e a porta COM/serial conectada.

4. Clique em **Carregar (Upload)** para compilar e gravar diretamente em cada placa.

### 3. Servidor Web e Gerador de Mapa do LiDAR (Raspberry Pi)

* **Servidor Web (`Web_Server/`):** Os arquivos da aplicação web (Python/Flask, templates HTML, CSS e JS) são implantados em `/opt/rover_portal/` na Raspberry Pi e executados diretamente pelo interpretador Python (ou gerenciados via serviço `systemd`).

* **Gerador de Mapa 2D do LiDAR (`Perifericos_Extras/lidar_map_generator v2.cpp`):** O código-fonte é copiado para dentro do diretório do SDK oficial da LDRobot (`ldlidar_stl_sdk/src/linux_demo/`) e compilado nativamente na Raspberry Pi linkando a biblioteca estática `libldlidar_driver.a` e o OpenCV:

  ```bash
  g++ -O3 src/linux_demo/lidar_map_generator.cpp \
      -I install/include/ldlidar_driver/include/core/ \
      -I install/include/ldlidar_driver/include/dataprocess/ \
      -I install/include/ldlidar_driver/include/filter/ \
      -I install/include/ldlidar_driver/include/logger/ \
      -I install/include/ldlidar_driver/include/networkcom/ \
      -I install/include/ldlidar_driver/include/serialcom/ \
      -I /usr/include/opencv4 \
      install/lib/ldlidar_driver/libldlidar_driver.a \
      -lopencv_core -lopencv_imgproc -lopencv_imgcodecs -lpthread \
      -o lidar_generator
  ```

  Quando executado, o binário gera e atualiza continuamente o mapa 2D diretamente na memória RAM compartilhada (`/dev/shm/lidar_map.jpg`), de onde é lido e exibido pelo servidor web sem causar desgaste no cartão SD/SSD.

## 4. Arquitetura do Firmware da ESP32-S3

### Concepção Teórica e Modularização (POO)

Para evitar a fragilidade e o acoplamento de códigos monolíticos, o firmware embarcado na **ESP32-S3** foi modelado segundo os princípios da **Programação Orientada a Objetos (POO)** e **Arquitetura Modular**. Cada subsistema físico ou lógico possui uma dupla dedicada de arquivos — um cabeçalho (`.h` em `include/`) definindo a interface pública da classe e um arquivo de implementação (`.cpp` em `src/`) encapsulando o estado interno e o acesso ao hardware, deixando o `main.cpp` responsável apenas por instanciar e orquestrar os módulos:

* **Camada de Definição de Hardware (`include/boards/hw_v1.h`):** Centraliza todo o mapeamento de pinos (GPIOs) da placa perfurada de interface com os drivers de potência e periféricos de baixo nível, desacoplando a lógica de software da fiação física.
* **Módulo de Odometria (`Encoder.h` / `Encoder.cpp`):** Encapsula a leitura dos 4 encoders em quadratura via periférico de hardware **PCNT** (*Pulse Counter*) da ESP32-S3, tratando a contagem de pulsos sem sobrecarregar a CPU com interrupções de software.
* **Módulo de Locomoção (`LocomotionDriver.h` / `LocomotionDriver.cpp`):** Gerencia o acionamento PWM e controle de direção das pontes H (drivers XY-160D) para os 4 motores, aplicando cinemática omnidirecional (Mecanum), rampas de aceleração/desaceleração e travas de segurança (*interlock* de reversão) validadas pelos encoders.
* **Módulo de Rádio Controle (`RadioELRS.h` / `RadioELRS.cpp`):** Decodifica o protocolo serial de baixa latência **CRSF** vindo do receptor ExpressLRS, aplicando zonas mortas (*deadbands*), normalização dos eixos de movimento e leitura das chaves de arme e seleção de modo.
* **Módulo de Controle de Missão (`MissionController.h` / `MissionController.cpp`):** Atua como supervisor de estados e multiplexador de segurança (`FAILSAFE_STOP`, `MANUAL_TELEOP` e `AUTONOMOUS_MISSION`). Embora atualmente o rover opere em teleoperação manual e *failsafe*, a arquitetura já deixa estruturada a máquina de estados para suportar modos de missão autônoma futuramente.
* **Módulo de Sensores de Gás (`GasSensor.h` / `GasSensor.cpp`):** Gerencia a varredura não-bloqueante do barramento I2C conectado aos conversores analógico-digitais externos **ADS1115**, realizando a leitura da matriz de sensores de gás e convertendo os sinais para concentração estimada (PPM).
* **Módulo GNSS/GPS (`GPS.h` / `GPS.cpp`):** Trata de forma assíncrona as sentenças NMEA recebidas via UART do módulo GPS (Holybro M10), disponibilizando coordenadas, altitude, velocidade e status de *fix*/satélites.
* **Módulo de Telemetria (`TelemetryManager.h` / `TelemetryManager.cpp`):** Consolida periodicamente os estados de todos os módulos anteriores e serializa um pacote estruturado em **JSON** enviado via porta Serial USB para a Raspberry Pi.
* **Testes Unitários Automatizados (`test/`):** Suíte de testes nativos (`test_motordriver.cpp` e `test_radiocontroler.cpp`) utilizando o framework *Unity* do PlatformIO para validar a lógica matemática, zonas mortas e proteções de frenagem no computador antes da gravação no hardware.

### Diagrama Ilustrativo da Arquitetura

```text
                       ┌───────────────────────────────────────────┐
                       │   Definição de Hardware (boards/hw_v1.h)  │
                       └─────────────────────┬─────────────────────┘
                                             │
        ┌────────────────────────────────────┼────────────────────────────────────┐
        │                                    │                                    │
        ▼                                    ▼                                    ▼
┌───────────────┐                  ┌───────────────────┐                  ┌───────────────┐
│   RadioELRS   │                  │ LocomotionDriver  │◄─────────────────│ RoverEncoder  │
│  (UART/CRSF)  │                  │  (PWM / XY-160D)  │   Feedback PCNT  │ (Hardware 4x) │
└───────┬───────┘                  └─────────▲─────────┘                  └───────┬───────┘
        │                                    │                                    │
        │     ┌──────────────────────────────┴──────────────────────────────┐     │
        │     │                                                             │     │
        ▼     │                                                             │     ▼
┌─────────────────────┐                                                   ┌───────────────┐
│  MissionController  │                                                   │  GasSensor &  │
│ (Failsafe / Manual  │                                                   │      GPS      │
│  / Missão Futura)   │                                                   │ (I2C / UART)  │
└──────────┬──────────┘                                                   └───────┬───────┘
           │                                                                      │
           └──────────────────────────────┬───────────────────────────────────────┘
                                          │
                                          ▼
                            ┌───────────────────────────┐
                            │     TelemetryManager      │
                            │  (Serialização JSON 10Hz) │
                            └─────────────┬─────────────┘
                                          │ USB Serial (CDC/UART)
                                          ▼
                            ┌───────────────────────────┐
                            │       Raspberry Pi        │
                            │   (Web Server / Painel)   │
                            └───────────────────────────┘
```

## 5. Subsistema de Visão FPV e Head-Tracking (ESP32-C6 + Modelo 3D)

### Arquitetura de Hardware e Montagem Mecânica

Para garantir resposta em tempo real e evitar sobrecarga na controladora principal do rover (ESP32-S3), o sistema de rastreamento de cabeça (*head-tracking*) do gimbal FPV opera de forma totalmente isolada por meio de duas placas **Seeed Studio XIAO ESP32-C6** — escolhidas pelo formato ultracompacto e baixo peso — comunicando-se diretamente ponto a ponto via protocolo **ESP-NOW**:

* **Unidade dos Óculos FPV (Transmissor):** Acoplada diretamente aos óculos de pilotagem em um suporte dedicado, reunindo uma **XIAO ESP32-C6**, um sensor inercial **MPU6050** (acelerômetro e giroscópio de 6 eixos via I2C) e um botão físico para recalibração rápida do ponto zero (centralização do campo de visão).

* **Unidade do Rover (Receptor e Gimbal 3D):** Montada na estrutura frontal do rover por meio de suportes impressos em **3D** (*Pan/Tilt*), integrando a segunda **XIAO ESP32-C6** e dois **servomotores** responsáveis por espelhar os movimentos horizontais (*Yaw/Pan*) e verticais (*Pitch/Tilt*) da câmera FPV. *(Nota: os servomotores são alimentados por linha regulada externa de 5 V com terra comum ao microcontrolador, evitando quedas de tensão no regulador de 3,3 V da XIAO.)*

### Funcionamento dos Códigos (`HeadTracking/`)

A divisão de processamento entre as duas placas concentra o cálculo matemático no transmissor e mantém o receptor leve e responsivo:

1. **Transmissor (`Transmissor_Oculos.cpp`):**

   * **Aquisição e Fusão Sensorial:** Realiza a leitura contínua dos eixos do acelerômetro e do giroscópio do **MPU6050**, combinando ambas as grandezas para obter uma estimativa angular condizente com o movimento real da cabeça.

   * **Filtragem e Tratamento:** Aplica um **filtro passa-baixa** para eliminar ruídos e vibrações de alta frequência, trunca as duas últimas casas decimais para estabilizar o sinal e converte os ângulos resultantes de *Pitch* e *Yaw* em valores inteiros mapeados para a faixa de atuação dos servos.

   * **Calibração e Envio ESP-NOW:** Monitora o botão de reset para redefinir o ponto central de referência a qualquer momento e gerencia a comunicação sem fio ponto a ponto, endereçando os pacotes diretamente ao **endereço MAC** da placa receptora.

2. **Receptor (`Receptor_Gimbal.cpp`):**

   * **Recepção Direta:** Escuta os pacotes **ESP-NOW** recebidos do transmissor contendo os ângulos inteiros alvo de *Pan* e *Tilt*.

   * **Zona Morta (*Deadband* de 1°) e Acionamento:** Antes de atualizar os pulsos PWM dos servomotores, aplica uma filtragem leve que ignora variações iguais ou inferiores a **1 grau** em relação à posição anterior, evitando tremores (*jitter*) causados por micro-oscilações residuais e acionando os servos apenas diante de movimentos efetivos.

## 6. Diagrama das Conexões e Placa Perfurada

Para garantir robustez física, imunidade a ruídos e conexões confiáveis sob a vibração contínua do rover, foi confeccionada uma **Placa de Circuito Perfurada (Protoboard de Ilhas)** dedicada para centralizar o cabeamento da **ESP32-S3**.

A placa foi projetada com soquetes fêmea (*headers*) para encaixe da ESP32-S3 DevKitC-1 e barramentos de conectores agrupados por setor físico, seguindo rigorosamente as definições de hardware de `boards/hw_v1.h`.

> ⚠️ **Nota de Projeto:** O pino `SERVO_SOLO_PIN` (GPIO 3), inicialmente previsto para o atuador linear do sensor de solo, **não foi utilizado** nesta versão por não termos integrado esse sensor físico no rover.

---

### Mapeamento Físico de Conexões da Placa Perfurada

| Periférico / Função | Pinos ESP32-S3 (GPIO) | Tipo de Sinal / Conector |
| :--- | :--- | :--- |
| **Módulo GPS M10 (UART 2)** | • RX: `GPIO 16`<br>• TX: `GPIO 17`<br>• Alimentação: `5V` / `3V3`, `GND` | Serial UART (NMEA / UBX) |
| **Encoders PCNT (4 Motores)** | • **M1 (Frente Esq):** Phase A = `GPIO 8`, Phase B = `GPIO 9`<br>• **M2 (Frente Dir):** Phase A = `GPIO 10`, Phase B = `GPIO 11`<br>• **M3 (Trás Esq):** Phase A = `GPIO 12`, Phase B = `GPIO 13`<br>• **M4 (Trás Dir):** Phase A = `GPIO 14`, Phase B = `GPIO 21`<br>• Alimentação: `5V`, `GND` | Contadores por Hardware (PCNT) |
| **Drivers de Potência (XY-160D)** | • **M1 (Driver 1):** ENA = `GPIO 4` (PWM), IN1 = `GPIO 5`, IN2 = `GPIO 6`<br>• **M2 (Driver 1):** ENB = `GPIO 7` (PWM), IN3 = `GPIO 35`, IN4 = `GPIO 36`<br>• **M3 (Driver 2):** ENA = `GPIO 37` (PWM), IN1 = `GPIO 38`, IN2 = `GPIO 39`<br>• **M4 (Driver 2):** ENB = `GPIO 40` (PWM), IN3 = `GPIO 41`, IN4 = `GPIO 42` | Saídas Digitais e PWM (5 kHz) |
| **Barramento I2C (Gases)** | • SDA: `GPIO 2`<br>• SCL: `GPIO 1`<br>• Alimentação: `5V`, `GND` | Barramento I2C (400 kHz) |
| **Rádio ExpressLRS (UART 1)** | • RX: `GPIO 47`<br>• TX: `GPIO 48`<br>• Alimentação: `5V`, `GND` | Protocolo Serial CRSF (420.000 baud) |
| **Comunicação Raspberry Pi 5** | • USB D- (`GPIO 19`), USB D+ (`GPIO 20`) | USB Nativo CDC / Telemetria JSON |

---

### Diagrama Esquemático da Placa Perfurada

O diagrama abaixo ilustra o mapeamento físico e as conexões soldadas em torno da ESP32-S3 na placa perfurada, correspondendo fielmente ao arranjo real:

![Diagrama de Conexões da Placa Perfurada](13912810940995127502.jpg)

### Representação Esquemática Textual (Layout de Bancada)

```text
====================================================================================================
                     ESQUEMÁTICO DE CONEXÕES — PLACA PERFURADA (ESP32-S3-WROOM-1U)
====================================================================================================

  [MÓDULO GPS M10 — UART2]                                           [BARRAMENTO I2C — ADS1115 (GASES)]
  +----------------------+                                          +--------------------------------+
  | TX (NMEA/UBX) -------|---> GPIO 16 (GPS_RX_PIN)                 | SDA -------------------> GPIO 2 |
  | RX (Config)   <------|---- GPIO 17 (GPS_TX_PIN)                 | SCL -------------------> GPIO 1 |
  | VCC (5V/3V3)  -------|--- 5V / 3V3                               | VDD -------------------> 5V     |
  | GND           -------|--- GND                                     | GND -------------------> GND    |
  +----------------------+                                          +--------------------------------+
                                                                    *(Pull-up I2C ref. 3.3V na ESP32)*
  [ENCODERS QUADRATURA — PCNT]
  +----------------------+                 ESP32-S3 DEVKIT
  | M1_A ----------------|---> GPIO 8      (Pinos Físicos)
  | M1_B ----------------|---> GPIO 9     +---------------+
  | M2_A ----------------|---> GPIO 10    | [3V3]   [G]   |---> GND (Comum)
  | M2_B ----------------|---> GPIO 11    | [3V3]   [TX]  |
  | M3_A ----------------|---> GPIO 12    | [RST]   [RX]  |
  | M3_B ----------------|---> GPIO 13    | [4]     [1]   |---> I2C SCL
  | M4_A ----------------|---> GPIO 14    | [5]     [2]   |---> I2C SDA
  | M4_B ----------------|---> GPIO 21    | [6]     [42]  |---> M4 IN4 (Dir B)
  | VCC / GND -----------|--- 5V / GND    | [7]     [41]  |---> M4 IN3 (Dir A)
  +----------------------+                | [15]    [40]  |---> M4 ENB (PWM)
                                          | [16]    [39]  |---> M3 IN2 (Dir B)
  [DRIVERS DE MOTOR — XY-160D]            | [17]    [38]  |---> M3 IN1 (Dir A)
  +----------------------+                | [18]    [37]  |---> M3 ENA (PWM)
  | M1 ENA (PWM)  <------|---- GPIO 4     | [8]     [36]  |---> M2 IN4 (Dir B)
  | M1 IN1 (DirA) <------|---- GPIO 5     | [3]     [35]  |---> M2 IN3 (Dir A)  [GPIO 3: N/U]
  | M1 IN2 (DirB) <------|---- GPIO 6     | [46]    [0]   |
  | M2 ENB (PWM)  <------|---- GPIO 7     | [9]     [45]  |
  | M2 IN3 (DirA) <------|---- GPIO 35    | [10]          |
  | M2 IN4 (DirB) <------|---- GPIO 36    | [11]          |
  | M3 ENA (PWM)  <------|---- GPIO 37    | [12]          |
  | M3 IN1 (DirA) <------|---- GPIO 38    | [13]          |
  | M3 IN2 (DirB) <------|---- GPIO 39    | [14]          |
  | M4 ENB (PWM)  <------|---- GPIO 40    | [21]          |
  | M4 IN3 (DirA) <------|---- GPIO 41    | [47]          |---> ELRS RX
  | M4 IN4 (DirB) <------|---- GPIO 42    | [48]          |---> ELRS TX
  | GND (Sinal)   <------|---- GND        | [20] [19]     |---> USB D+ / D- (Raspberry Pi 5)
  +----------------------+                +---------------+
  *(Potência VIN+/VIN- dos XY-160D                                  [RÁDIO EXPRESSLRS — UART1 / CRSF]
   vem direto da bateria/UBEC; GND comum)*                           +--------------------------------+
                                                                    | TX -------------------> GPIO 47|
  [NÃO UTILIZADO]                                                   | RX <------------------- GPIO 48|
  • GPIO 3 (SERVO_SOLO_PIN): Sem conexão na placa perfurada.         | 5V / GND -------------> 5V/GND|
                                                                    +--------------------------------+
====================================================================================================
```

```text
====================================================================================================
                  ESQUEMÁTICO DE CONEXÕES — PLACA PERFURADA DE GASES (ADS1115 + BUCK)
====================================================================================================

  [ENTRADA DE ENERGIA]                 [REGULADOR DC-DC BUCK (Ex.: XL4015)]
  +--------------------+                 +----------------------------------+
  | Bateria / Fonte ---|--- IN+ -------->| IN+                    OUT+ ----|---> Linha 5V (Sensores e VDD ADS1115)
  | GND (Comum) -------|--- IN- -------->| IN-                    OUT- ----|---> Linha GND (Comum)
  +--------------------+                 +----------------------------------+
                                         *(Ajuste via trimpot azul para saída regulada em ~5,0 V)*

  [SENSORES DE GÁS (MQ / MP)]           [CONVERSORES ADC I2C (ADS1115 — 2 Módulos no Centro)]
  +-------------------------+            +----------------------------------------------------+
  | Sensor 1: VCC/GND ------|--- 5V/GND  | Módulo ADS1 (End. 0x48 — ADDR -> GND)             |
  |           AO -----------|----------->| A0 (Entrada Analógica 0..5V)                     |
  |                         |            | A1 (Entrada Analógica 0..5V)                     |
  | Sensor 2: VCC/GND ------|--- 5V/GND  | A2 (Entrada Analógica 0..5V)                     |
  |           AO -----------|----------->| A3 (Entrada Analógica 0..5V)                     |
  |                         |            +----------------------------------------------------+
  | Sensor 3: VCC/GND ------|--- 5V/GND  | Módulo ADS2 (End. 0x49 — ADDR -> VDD)             |
  |           AO -----------|----------->| A0 (Entrada Analógica 0..5V)                     |
  |                         |            | A1 (Entrada Analógica 0..5V)                     |
  | Sensor 4: VCC/GND ------|--- 5V/GND  | A2 (Entrada Analógica 0..5V)                     |
  |           AO -----------|----------->| A3 (Entrada Analógica 0..5V)                     |
  |                         |            +----------------------------------------------------+
  | (+ demais sensores      |            *(VDD = 5V para faixa 0..5V; pull-ups I2C -> 3,3V na ESP32-S3)*
  |  ao redor da placa;     |
  |  saída DO não utilizada)|
  +-------------------------+

  [SAÍDA CENTRAL DA PLACA (3 PINOS -> BARRAMENTO I2C DA ESP32-S3)]
  +----------------------------------------------------------------------+
  | Pino Central 1: GND  ---------> GND Comum (ESP32-S3 / Regulador)     |
  | Pino Central 2: SCL  ---------> GPIO 1 (I2C_SCL_PIN na ESP32-S3)     |
  | Pino Central 3: SDA  ---------> GPIO 2 (I2C_SDA_PIN na ESP32-S3)     |
  +----------------------------------------------------------------------+
====================================================================================================
```

```text
====================================================================================================
                  DIAGRAMA GERAL DE ALIMENTAÇÃO E CONEXÕES — ROVER MODULAR FPV
====================================================================================================

                                        [ BATERIA PRINCIPAL ]
                                        +-------------------+
                                        | Bateria (12V / 3S)|
                                        +---------+---------+
                                                  |
                                                  v
                                     [ PLACA DE DISTRIBUIÇÃO ]
                     +----------------------------+----------------------------+
                     |                            |                            |
                     v                            v                            v
           [ DRIVER LOCOMOÇÃO 1 ]       [ DRIVER LOCOMOÇÃO 2 ]               [ UBEC ]
           +--------------------+       +--------------------+       +---------+---------+
           | Entrada Potência   |       | Entrada Potência   |       | Saída 12V         |
           | (Bateria / PDB)    |       | (Bateria / PDB)    |       | Saída 5.2V        |
           +--------------------+       +--------------------+       +----+---------+----+
                     |                            |                         |         |
                     | (Sinais PWM/Dir/GND)       | (Sinais PWM/Dir/GND)    |         |
                     +-------------+--------------+                         |         |
                                   |                                      |         |
                                   v                                      |         |
                            [ ESP32-S3 ] <--------------------------------+         |
                          (Controle Baixo                                 |         |
                             Nível)                                       |         |
                                   ^                                      v         v
                                   | (USB)                       [ Câmera FPV ]  [ Raspberry Pi ]
                                   |                                (12V)       (5.2V)
                     +-------------+--------------------------------------+         |
                     |                                                    |         |
                     | (USB)                                              |         |
                     +---------------------------+                        |         |
                                                 |                        |         |
                                                 v                        |         |
                                           [ LiDAR 360° ]                 |         |
                                                 ^                        |         |
                                                 | (USB)                  |         |
                     +---------------------------+                        |         |
                     |                                                    |         |
                     +---------------------------+                        |         |
                                                 |                        |         |
                                                 v                        |         |
                                        [ Câmera Térmica ]                |         |
                                                                          |         |
  [ PLACA DE DISTRIBUIÇÃO ]                                               |         |
         |                                                                |         |
         +---> [ Regulador Sensores de Gás ] ---> [ Placa Sensores de Gás ]         |
         |                                                                |         |
         +---> [ Regulador ESP32 / Head-Tracking ] ----+----------------+         |
                                                        |                           |
                                                        +---> [ ESP32 / Servos Head-Tracking ]

  Resumo das 3 conexões USB na Raspberry Pi:
  • USB 1: ESP32-S3
  • USB 2: LiDAR 360°
  • USB 3: Câmera Térmica
====================================================================================================
```

## 7. SDK do LiDAR 360° e Repositório de Referência

O rover utiliza o sensor **LiDAR 360° LDRobot D500 (módulo STL-19P)**, que compartilha o mesmo protocolo e perfil de comunicação do modelo **LD19** (`230400 bps` via adaptador serial USB).

Para a integração na Raspberry Pi, foi utilizado diretamente o **SDK oficial em C++ para Linux** disponibilizado pela própria fabricante (**Shenzhen LDROBOT Co., LTD**):

* **Repositório Oficial do SDK (GitHub):** [ldrobotSensorTeam/ldlidar_stl_sdk](https://github.com/ldrobotSensorTeam/ldlidar_stl_sdk)

### Como o SDK foi utilizado no projeto

1. **Consulta à Documentação Oficial:** O `README.md` do repositório oficial possui instruções em chinês na parte superior e a versão completa em **inglês** logo abaixo (*Instructions*), detalhando a clonagem, permissões de porta serial e compilação via script (`auto_build.sh`).
2. **Download e Compilação do SDK Base:** O repositório `ldlidar_stl_sdk` foi clonado e compilado diretamente na Raspberry Pi para gerar os cabeçalhos e a biblioteca estática do driver (`libldlidar_driver.a`).
3. **Adaptação para Geração de Imagens 2D:** Tomando como base o código de exemplo do próprio SDK, foi desenvolvido o arquivo customizado `Perifericos_Extras/lidar_map_generator v2.cpp`. Ele utiliza o driver oficial para capturar as varreduras em tempo real, converte os pontos polares em um mapa 2D com OpenCV e salva a imagem continuamente na memória compartilhada da Raspberry Pi (`/dev/shm/lidar_map.jpg`), onde é consumida e exibida pelo servidor web (`Web_Server/`).