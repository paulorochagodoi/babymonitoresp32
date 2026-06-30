# OpenBabyMonitor ESP32

Porte do projeto [OpenBabyMonitor](https://github.com/lars-frogner/OpenBabyMonitor)
(originalmente para Raspberry Pi) para o microcontrolador **ESP32**. Reescreve e
adapta todas as funcionalidades e aplicações do projeto original — modos de
operação, detecção de choro, streaming de áudio e vídeo, histórico de eventos,
configurações, rede e interface web multilíngue — para rodar como **firmware**
em um ESP32, sem necessidade de Linux, PHP, MySQL ou Python.

> **Aviso:** Assim como o projeto original, este **não** é um produto profissional
> de monitoramento de bebês. É um projeto _faça você mesmo_, sem garantia de
> confiabilidade. Não confie o bem-estar do seu filho a ele.

---

## Por que um porte, e não uma cópia

O OpenBabyMonitor original é um sistema completo de Raspberry Pi:

| Camada original (Raspberry Pi) | Equivalente neste porte (ESP32) |
| --- | --- |
| Aplicação web em **PHP** (`site/public/*.php`) | API REST + SPA estática servida da LittleFS (`WebServerManager`) |
| Banco de dados **MySQL** | Configurações em **NVS** + histórico em **LittleFS** |
| Controle em **Python** (`control/*.py`) | Tarefas em C++ (`ModeController`, `AudioInput`, `CryDetector`) |
| Detecção de choro com **ONNX/OpenCV** | Limiar de som + classificador espectral leve (com gancho para TensorFlow Lite Micro) |
| Microfone **USB** | Microfone **I2S MEMS** (INMP441) |
| **Pi Camera** | **OV2640** (ESP32-CAM) |
| `hostapd`/`wpa_supplicant`/scripts shell | `WiFiManager` (STA + AP, portal cativo, redes salvas) |
| Sessões PHP | Tokens de sessão + cookie (`Auth`) |

Os quatro modos de operação (**Standby**, **Notify**, **Listen**, **Observe**),
o histórico de eventos com filtros, as configurações e os três idiomas
(**inglês**, **norueguês** e **português do Brasil**) foram preservados.

---

## Funcionalidades

- **Quatro modos**, controlados pelo navegador:
  - **Standby** (espera) — ocioso, microfone liberado, teste de latência.
  - **Notify** (notificar) — grava e interpreta o áudio e envia notificação
    quando o bebê chora. Mostra a interpretação ao vivo (ambiente/choro/balbucio).
  - **Listen** (ouvir) — transmite áudio ao vivo para o navegador, com
    visualização de onda ou espectro de frequências.
  - **Observe** (observar) — transmite vídeo MJPEG (+ áudio) — apenas no ESP32-CAM.
- **Detecção de choro** por dois métodos (como no original):
  - _Limiar de nível de som_ (`sound_level_threshold`).
  - _Rede neural_ (`small_network` / `large_network`) — aqui implementada como um
    classificador espectral leve embarcado, com a mesma lógica de janela
    deslizante, fração e probabilidade de notificação.
- **Histórico de eventos** persistente, com filtros (todos/som/choro/balbucio/misto),
  agrupamento por dia e opção de limpar.
- **Interface web multilíngue** (en / no / pt-br) acessível por qualquer celular
  ou computador, sem app nem receptor dedicado.
- **Rede dupla**: conecta-se ao Wi-Fi local (modo cliente) **ou** cria seu
  próprio ponto de acesso (`babymonitor`), com fallback automático e portal cativo.
- **Notificações no navegador** (Web Notifications) com som de fallback.
- **Monitoramento** de temperatura, memória e tempo ligado, com proteção contra
  superaquecimento (volta para Standby).
- **Configurações** completas para detecção, áudio, vídeo, rede e sistema,
  persistidas e ajustáveis pela interface.

---

## Equipamento

### Perfil 1 — Somente áudio (`esp32dev`)
- Uma placa **ESP32** (ex.: ESP32 DevKit v1, WROOM-32).
- Um microfone **I2S MEMS** — **INMP441** (recomendado), ICS-43434 ou SPH0645.
- Fonte 5 V / cabo micro-USB (ou power bank).

### Perfil 2 — Áudio + vídeo (`esp32cam`)
- Uma placa **AI-Thinker ESP32-CAM** (com câmera OV2640 e PSRAM).
- Um microfone **I2S MEMS** (INMP441).
- Adaptador **USB-serial** (FTDI) para gravar a ESP32-CAM (ela não tem USB).

---

## Ligações (wiring)

### Microfone I2S (INMP441)

| INMP441 | ESP32 (`esp32dev`) | ESP32-CAM (`esp32cam`) |
| --- | --- | --- |
| VDD | 3V3 | 3V3 |
| GND | GND | GND |
| L/R | GND (canal esquerdo) | GND |
| WS  | GPIO 25 | GPIO 15 |
| SCK | GPIO 26 | GPIO 14 |
| SD  | GPIO 33 | GPIO 13 |

Os pinos podem ser alterados em [`include/bm_config.h`](include/bm_config.h).
Na ESP32-CAM os pinos foram escolhidos para não conflitar com a câmera.

Veja [`docs/wiring.md`](docs/wiring.md) para detalhes e dicas.

---

## Compilar e gravar (PlatformIO)

O projeto usa [PlatformIO](https://platformio.org/). Instale a extensão do
VS Code ou o `pio` via linha de comando.

1. **Firmware:**
   ```bash
   # Placa de áudio
   pio run -e esp32dev -t upload

   # ESP32-CAM (mantenha IO0->GND para entrar em modo de gravação)
   pio run -e esp32cam -t upload
   ```

2. **Interface web (sistema de arquivos LittleFS):** os arquivos da pasta
   [`data/`](data/) (HTML, CSS, JS, idiomas, som) precisam ser enviados para a
   partição LittleFS:
   ```bash
   pio run -e esp32dev -t uploadfs     # ou -e esp32cam
   ```

3. Abra o monitor serial para acompanhar o boot:
   ```bash
   pio device monitor
   ```

---

## Primeiro uso

1. Ligue o ESP32. Se não houver rede conhecida salva, ele cria o ponto de
   acesso **`babymonitor`** (senha padrão **`babymonitor`**).
2. Conecte seu celular a essa rede. O portal cativo deve abrir automaticamente;
   se não, acesse **http://192.168.4.1**.
3. Faça login com a senha padrão **`babymonitor`**.
4. **Troque as senhas** em _Configurações → Rede_ (senha do site e do ponto de
   acesso) e, se quiser, conecte o dispositivo ao seu Wi-Fi doméstico.

> Ao conectar a uma rede local, acesse pelo IP mostrado no monitor serial
> (ou pelo hostname `babymonitor`, dependendo do roteador).

---

## Segurança e limitações

- A comunicação é por **HTTP** na rede local (o ESP32 não tem capacidade prática
  para TLS + streaming simultâneo). Use apenas em rede confiável.
- O **classificador de choro embarcado** é uma versão leve (análise espectral
  por FFT), bem mais simples que as CNNs ONNX do projeto original. Ele segue a
  mesma lógica de notificação, mas é menos preciso. O método
  `CryDetector::classify()` é o ponto único onde um modelo **TensorFlow Lite
  Micro** pode ser conectado para recuperar a precisão da rede neural completa.
- O streaming de vídeo exige a **ESP32-CAM** (com PSRAM). Nas placas sem câmera o
  modo Observe fica desativado.
- O relógio é sincronizado pelo navegador no login (os carimbos de hora do
  histórico dependem disso).

---

## Estrutura do projeto

```
babymonitoresp32/
├── platformio.ini        # ambientes esp32dev (áudio) e esp32cam (vídeo)
├── partitions.csv        # tabela de partições (app grande + LittleFS)
├── include/bm_config.h   # pinos e constantes
├── src/                  # firmware (C++)
│   ├── main.cpp
│   ├── Settings.*        # configurações persistidas (NVS)
│   ├── WiFiManager.*     # STA + AP, redes salvas, portal cativo
│   ├── Auth.*            # login por senha + sessões
│   ├── WebServerManager.* # API REST + SSE + WebSocket + arquivos estáticos
│   ├── ModeController.*  # máquina de estados dos 4 modos
│   ├── AudioInput.*      # captura I2S do microfone
│   ├── CryDetector.*     # detecção de choro (limiar + classificador)
│   ├── Camera.*          # OV2640 / MJPEG (ESP32-CAM)
│   ├── Events.*          # histórico de eventos (LittleFS)
│   └── Monitoring.*      # temperatura / memória / status
├── data/                 # interface web (enviada via uploadfs)
│   ├── index.html
│   ├── css/main.css
│   ├── js/{app,pages}.js
│   ├── lang/{en,no,pt-br}/ui.json
│   └── media/notification.mp3
└── docs/wiring.md
```

---

## Créditos e licença

- Projeto original **OpenBabyMonitor** por Lars Frogner —
  <https://github.com/lars-frogner/OpenBabyMonitor>.
- Este porte para ESP32 mantém a licença **GNU GPL v3** (veja [`LICENSE`](LICENSE)),
  como obra derivada do original.
