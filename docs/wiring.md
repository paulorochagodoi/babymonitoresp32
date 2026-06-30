# Guia de ligações (wiring)

## Microfone I2S MEMS (INMP441)

O INMP441 é um microfone digital I2S de 24 bits, ideal para o ESP32. Ele é lido
pelo periférico I2S configurado em `AudioInput`.

```
        INMP441
      ┌──────────┐
      │ VDD  GND │
      │ SD   L/R │
      │ WS   SCK │
      └──────────┘
```

### Perfil de áudio (`esp32dev`)

| Pino INMP441 | Liga em (ESP32) | Observação |
| --- | --- | --- |
| VDD | 3V3 | Alimente em 3,3 V (NÃO 5 V) |
| GND | GND | |
| L/R | GND | Seleciona o canal esquerdo (esperado pelo firmware) |
| WS  | GPIO 25 | Word Select (LRCLK) |
| SCK | GPIO 26 | Bit Clock (BCLK) |
| SD  | GPIO 33 | Dados (DOUT do mic → DIN do ESP32) |

### Perfil com câmera (`esp32cam`)

Na AI-Thinker ESP32-CAM a maioria dos GPIOs é usada pela câmera e pelo slot SD.
Estes três pinos ficam livres no header lateral:

| Pino INMP441 | Liga em (ESP32-CAM) |
| --- | --- |
| VDD | 3V3 |
| GND | GND |
| L/R | GND |
| WS  | GPIO 15 |
| SCK | GPIO 14 |
| SD  | GPIO 13 |

> Se usar o cartão microSD da ESP32-CAM ao mesmo tempo, podem ocorrer conflitos
> de pinos — desative o SD ou escolha outros GPIOs em `include/bm_config.h`.

## Gravando a ESP32-CAM

A ESP32-CAM não tem USB. Para gravar:

1. Ligue um adaptador USB-serial (FTDI 3,3 V): `TX→U0R`, `RX→U0T`, `GND→GND`,
   `5V→5V`.
2. Conecte **GPIO0 → GND** para entrar em modo de gravação.
3. Rode `pio run -e esp32cam -t upload` (e depois `-t uploadfs`).
4. Remova o jumper GPIO0↔GND e pressione RESET para rodar o firmware.

## LED de status

Um LED pisca em cadência diferente conforme o modo (Standby lento → Observe
rápido). Pino configurável em `include/bm_config.h` (`BM_STATUS_LED_PIN`). Na
ESP32-CAM é usado o LED vermelho da placa (ativo em nível baixo).
