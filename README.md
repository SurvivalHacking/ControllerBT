# BT-JOYSTICK for Vectrex

**Joypad Bluetooth e USB con anello LED, display OLED e minigiochi integrati, basato su nRF52840**

Progetto di **Salvatore Balestrieri (MatixVision)** e **Davide Gatti (Survival Hacking)**
Firmware versione **2.5.2** — ottobre 2026
Licenza **GPL v3**

[www.survivalhacking.it](https://www.survivalhacking.it)

---

## Cos'è

BT-JOYSTICK è un joypad senza fili pensato per il **Vectrex** (in abbinamento al progetto Vectrex-X32), ma utilizzabile con qualunque dispositivo che accetti un gamepad standard. Funziona in **Bluetooth (BLE)** oppure **via cavo USB**, senza driver, e viene riconosciuto come normale gamepad HID.

Ha un **anello di 16 LED RGB** che reagisce ai movimenti dello stick e ai pulsanti, un piccolo **display OLED** con menu di configurazione e, per i momenti di attesa, **quattro minigiochi** giocabili direttamente sul joypad.

---

## Caratteristiche

- **Doppia modalità**: Bluetooth Low Energy e USB HID cablato
- **Stick analogico** con calibrazione automatica del centro all'accensione
- **5 pulsanti di gioco**: 4 pulsanti colorati più il clic dello stick
- **Anello LED RGB** (16 LED WS2812):
  - "respiro" blu quando il Bluetooth non è collegato
  - 8 effetti luminosi che cambiano a caso quando è collegato
  - un cursore luminoso che segue la direzione dello stick
  - un'"esplosione" colorata a ogni pressione dei pulsanti
- **Display OLED 0,91"** (128×32): scritta scorrevole all'avvio, nome Bluetooth, menu e screensaver
- **Screensaver Pac-Man** dopo 2 minuti di inattività
- **Buzzer** con melodia di avvio ed effetti sonori nei menu e nei giochi
- **Minigiochi integrati**: Pong, Racer, Doom (labirinto in 3D) e Pac-Man 3D
- **Batteria ricaricabile** LiPo con interruttore di accensione

Il joypad compare come **"Vectrex BLE"** in Bluetooth e come **"Vectrex-X32 BLE/USB PAD Vision"** via USB.

---

## Materiale necessario

| Componente | Q.tà | Link |
|---|---|---|
| Scheda **nRF52840** (Pro Micro) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c33frMyf) |
| Display **OLED 0,91"** SSD1306 128×32 (I2C) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4PhDmPl) |
| Scheda **4 pulsanti** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4M3F7Wr) |
| **Joystick** analogico (tipo KY-023 / HW-504) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c3knd6Xl) |
| **Anello LED WS2812** 16 LED (Ø int. 32 mm, Ø est. 45 mm) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4PCx4Un) |
| Modulo **buzzer** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c2zHnLAB) |
| Pulsante **6×6×4,3 mm** (MENU e SELECT) | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c33frMyf) |
| Interruttore **8×8 ON/OFF** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4a8D1wF) |
| Batteria LiPo **703048**, 3,7 V, 1000 mAh | 1 | [Amazon](https://link.amazon/B09wq8WrY) |

---

## Montaggio

Lo schema completo dei collegamenti è nel file **Schema_Joy.pdf**. Prima di cablare, tre accorgimenti:

- **Scheda nRF52840: va fatto un ponticello sotto la scheda**, nel punto indicato nello schema.
- **Scheda 4 pulsanti: va rimosso il LED** di alimentazione.
- **Scheda 4 pulsanti: la polarità invertita del connettore è voluta.** Collegala esattamente come nello schema.

### Collegamenti

| Componente | Segnale | Pin nRF52840 |
|---|---|---|
| Pulsante 1 | OUT | P0.11 |
| Pulsante 2 | OUT | P1.15 |
| Pulsante 3 | OUT | P0.02 |
| Pulsante 4 | OUT | P0.10 |
| Joystick | X | P0.31 |
| Joystick | Y | P0.29 |
| Joystick | SW (clic) | P1.00 |
| Anello LED | DIN | P0.24 |
| Pulsante MENU (M) | — | P0.22 (l'altro capo a GND) |
| Pulsante SELECT (S) | — | P0.09 (l'altro capo a GND) |
| Buzzer | I/O | P0.06 |
| Display OLED | SDA | P0.17 |
| Display OLED | SCK | P0.20 |

I pin si possono cambiare all'inizio dello sketch, nella sezione **CONFIGURAZIONE PIN**.

Il firmware è impostato per la scheda 4 pulsanti indicata nella distinta. Se usi pulsanti di altro tipo, cambia `BUTTON_ACTIVE_LOW` e `BUTTON_USE_PULLUP` nella sezione **CONFIGURAZIONE TIPO PULSANTI**: le combinazioni sono spiegate nei commenti.

---

## Compilazione (Arduino IDE)

1. Apri **File → Preferenze**. In **URL aggiuntivi per il Gestore schede** aggiungi:
   ```
   https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
   ```
2. Apri **Strumenti → Scheda → Gestore schede**, cerca **"nRF"** e installa **Adafruit nRF52**.
3. Seleziona la scheda **Adafruit Feather nRF52840 Express**.
4. Installa dal Gestore librerie: **Adafruit NeoPixel**, **Adafruit GFX** e **Adafruit SSD1306**. Le librerie Bluetooth e USB sono già incluse nel pacchetto Adafruit nRF52.
5. Apri lo sketch e caricalo.

---

## Uso

### Comandi

| Pulsante | Azione |
|---|---|
| **MENU** tenuto premuto (circa 1 s) | Apre o chiude il menu. Durante un gioco, torna al menu |
| **MENU** premuto brevemente | Passa alla voce successiva del menu |
| **SELECT** | Cambia il valore della voce o avvia il gioco |

Se nessun pulsante viene premuto per 15 secondi, il menu si chiude da solo.

### Voci del menu

| Voce | Funzione |
|---|---|
| **Bluetooth** | Attiva o disattiva il Bluetooth |
| **Ring RGB** | Accende o spegne l'anello LED |
| **RF Power** | Potenza del Bluetooth: 0, 4 o 8 dBm |
| **Brightness** | Luminosità dell'anello LED |
| **Invert X / Invert Y** | Inverte gli assi dello stick |
| **Play Pong / Racer / Doom / Pac3D** | Avvia un minigioco |
| **Reset** | Riavvia il joypad |

Le impostazioni del menu valgono fino allo spegnimento: alla riaccensione tornano ai valori predefiniti scritti nello sketch, nella sezione **CONFIGURAZIONE RUNTIME**.

### Minigiochi

| Gioco | Comandi |
|---|---|
| **Pong** | Stick su/giù per muovere la racchetta, contro il computer |
| **Racer** | Stick a destra/sinistra per evitare gli ostacoli |
| **Doom** | Stick per muoversi e girarsi, **pulsante 1** per sparare. Trova l'uscita del labirinto |
| **Pac3D** | Pac-Man in prima persona: mangia tutti i puntini ed evita i fantasmi |

---

## Personalizzazione

Nello sketch si possono regolare tra l'altro:

| Impostazione | Cosa regola |
|---|---|
| `ADC_DEADZONE` | Sensibilità dello stick: valori più alti richiedono movimenti più decisi |
| `IDLE_TIMEOUT_MS` | Dopo quanto tempo parte lo screensaver |
| `SAVER_SOUND_ENABLED` | Suoni dello screensaver: `true` attivi, `false` muti |
| `BLE_NAME` | Nome con cui il joypad compare in Bluetooth |

---

## Licenza

Questo progetto è distribuito con licenza
**Creative Commons – Attribuzione – Non Commerciale 4.0 Internazionale (CC BY-NC 4.0)**.

Puoi condividerlo e modificarlo liberamente, **citando l’autore**
(Davide Gatti / [survivalhacking](https://github.com/survivalhacking)) e **senza scopi commerciali**.

🔗 [https://creativecommons.org/licenses/by-nc/4.0/](https://creativecommons.org/licenses/by-nc/4.0/)

