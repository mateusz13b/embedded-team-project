# Audio acquisition – vetva `audio_branch`

Časť tímového projektu **rozpoznávanie hlasových povelov na STM32** (dopredu, dozadu, vľavo, vpravo → šípka na displeji).

![Setup](docs/setup.jpg)

## Čo je cieľ tejto časti

Neurónová sieť (vetva `NN-part`) sa učí na zvuku vo formáte **mono, 16 kHz, 16-bit PCM (int16), 1 s = 16 000 vzoriek** a robí z neho log-spektrogram (STFT 512/256, Hann, `log1p`). Aby sieť na doske dostala rovnaký vstup ako pri tréningu, doska musí zo živého mikrofónu vyrobiť **presne tento formát**.

Úloha tejto vetvy je teda:
1. **zachytiť zvuk** z mikrofónu presne 16 000-krát za sekundu,
2. **nestratiť ani jednu vzorku** (zvuk je nepretržitý tok),
3. **previesť ho na int16** so stredom v nule,
4. **poslať ho do PC** a uložiť ako `.wav` – na kontrolu kvality a na nahrávky z dosky (test / doplnenie datasetu).

Celá cesta signálu:
```
mikrofón MAX9814 ──► ADC1 (PA0) ──► DMA ──► adc_buf[512] ──► −offset, ×16 ──► int16 ──► UART ──► PC (.wav)
                        ▲
                 TIM2 TRGO 16 kHz
```
### Ako čítať tento README
1. **[Hardvér a zapojenie](#hardvér)** – čo je pripojené kam.
2. **[Kompletné nastavenia v CubeMX](#kompletné-nastavenia-v-cubemx-ioc)** – všetko, čo je nastavené v `mic_acquisition.ioc`, na jednom mieste (hodnota, prečo, v ktorom kroku vznikla).
3. **[Postup vývoja – kroky 1 až 9a](#postup-vývoja)** – v poradí, ako sme to robili: prečo krok, čo sa nastavilo, kód a **overenie**. Overovacie výpisy (`hello mic`, `1 s`, hodnoty ADC, `TC/s`, min/max) boli **dočasné testy** – vo finálnom kóde už nie sú.
4. **[Krok 10 – zabalenie do modulu](#krok-10--zabalenie-do-modulu-audio)** – ako sa kód z `main.c` presunul do funkcií modulu `audio` a ako ho použiť na inej doske.

> **Pre ďalších členov tímu:** na prevzatie stačí krok 10 a nastavenia CubeMX.

## Hardvér

| Súčiastka | Model |
|---|---|
| Doska | NUCLEO-F303K8 (STM32F303K8T6, 64 MHz, 64 KB Flash, 12 KB RAM) |
| Mikrofón | MAX9814 – elektretový mikrofón so zosilňovačom a AGC, analógový výstup |
| Tlačidlo | bežné tlačidlo (push button) |

Táto doska slúži ako **vývojová** – finálna integrácia prebehne na doske kolegov (12 KB RAM nestačí na model). Kód je preto písaný tak, aby sa dal preniesť (mení sa len konfigurácia periférií v CubeMX).

## Zapojenie

| Odkiaľ | Kam (Nucleo) | Pin MCU | Prečo |
|---|---|---|---|
| MAX9814 **Out** | **A0** | PA0 | analógový signál → vstup ADC1, kanál IN1 |
| MAX9814 **Vdd** | **3V3** | – | napájanie 3,3 V – výstup mikrofónu tak ostane v rozsahu ADC 0–3,3 V (pri 5 V by mohol presiahnuť) |
| MAX9814 **GND** | **GND** | – | spoločná zem, bez nej by napätie nemalo referenciu |
| MAX9814 **Gain**, **AR** | nezapojené | – | Gain voľný → zosilnenie 60 dB (potlač na module); AR – predvolená rýchlosť AGC |
| Tlačidlo – strana 1 | **D2** | PA12 | vstup GPIO |
| Tlačidlo – strana 2 | **GND** | – | stlačenie spojí PA12 so zemou → log. 0 |
| UART | cez USB kábel | PA2 (TX), PA15 (RX) | na doske prepojené so ST-LINK, ktorý funguje ako prevodník USB ↔ UART (virtuálny COM port) – žiadne káble |

Zdroj: používateľská príručka dosky **UM1956** (Nucleo-32) – tabuľka pinov (A0 = PA0, D2 = PA12, VCP = PA2/PA15).

---

## Kompletné nastavenia v CubeMX (.ioc)

Všetko nižšie je uložené v `mic_acquisition.ioc` (súbor nastavení CubeMX). Kód periférií (`adc.c`, `tim.c`, `usart.c`, `gpio.c`, `dma.c`) z neho **generuje** CubeMX tlačidlom *Generate Code* – preto sa nastavenia menia v `.ioc`, nie ručne v týchto súboroch (pri ďalšom generovaní by sa prepísali). Vlastný kód je len v blokoch `USER CODE BEGIN … END` a vo vlastných súboroch (`audio*.c`, `spectro.c`), ktoré CubeMX nemení.

### Projekt (Project Manager)
| Nastavenie | Hodnota | Prečo |
|---|---|---|
| Doska / MCU | NUCLEO-F303K8 / STM32F303K8T6 (LQFP32) | pridelená doska |
| Toolchain / IDE | **STM32CubeIDE** | projekt sa otvára a prekladá v CubeIDE (nie EWARM/Keil) |
| Firmware package | STM32Cube FW_F3 V1.11.6 | knižnica drivers pre F3 |
| Code Generator → *Generate peripheral initialization as a pair of .c/.h files* | **zapnuté** | každá periféria vo vlastnom súbore (`usart.c`, `adc.c`…), prehľadnejšie |
| Code Generator → *Copy only the necessary library files* | zapnuté | menší projekt |
| Advanced Settings → Driver Selector | **LL** pre RCC, GPIO, DMA, ADC, USART, TIM | tenká vrstva nad registrami, ako na cvičeniach VRS (namiesto HAL) |
| Heap / Stack | 0x200 / 0x400 | predvolené |

### Hodiny (Clock Configuration)
| Nastavenie | Hodnota | Prečo |
|---|---|---|
| Zdroj | **HSI 8 MHz** → /2 → PLL ×16 | bez externého kryštálu |
| SYSCLK, HCLK (AHB /1) | **64 MHz** | maximum, ktoré dá HSI cez PLL |
| APB1 prescaler | **/2 → 32 MHz** | APB1 smie mať max. 36 MHz (datasheet) |
| APB1 Timer clocks | **64 MHz** (×2, lebo prescaler ≠ 1) | z tejto hodnoty sa počíta ARR časovača TIM2 |
| APB2 | /1 → 64 MHz | |
| ADC12 clock | PLL /1 = 64 MHz (`LL_RCC_ADC12_CLKSRC_PLL_DIV_1`) | asynchrónne hodiny ADC |

### Piny (Pinout)
| Pin MCU | Na doske | Funkcia v CubeMX | Nastavenie | Krok |
|---|---|---|---|---|
| PA0 | A0 | **ADC1_IN1** | IN1 Single-ended | 4 |
| PA2 | (ST-LINK) | **USART2_TX** | Asynchronous, AF7 | 1 |
| PA15 | (ST-LINK) | **USART2_RX** | Asynchronous, AF7 | 1 |
| PA12 | D2 | **GPIO_Input** | **Pull-up** | 2 |
| PA13 / PA14 | (ST-LINK) | SYS_JTMS-SWDIO / SYS_JTCK-SWCLK | Serial Wire | 1 |

Mapovanie pinov dosky (A0, D2) na piny MCU: príručka **UM1956** (Nucleo-32). Žlté výstrahy „Partly disabled conflict“ pri SYS, USART2 a TSC sú v poriadku – hovoria len, že niektoré iné režimy (JTAG, CTS, dotykové tlačidlá) nemajú voľné piny; tie nepoužívame.

### System Core
| Periféria | Nastavenie | Hodnota | Prečo |
|---|---|---|---|
| **SYS** | Debug | **Serial Wire** | PA13/PA14 vyhradené pre programátor ST-LINK |
| **GPIO** | PA12 | Input, **Pull-up** | uvoľnené tlačidlo = 1, stlačené (spojené s GND) = 0; bez pull-up by pin „visel vo vzduchu“ |
| **DMA** | ADC1 → DMA1 Channel 1 | Peripheral To Memory, **Circular**, Priority Low | nepretržitý tok vzoriek do RAM (krok 5) |
| | Increment Address | Memory ✓, Peripheral ✗ | z jedného registra DR do poľa |
| | Data Width | Half Word / Half Word | 12-bit výsledok sa nezmestí do bajtu |
| **NVIC** | Priority Group | 4 bity preemption | predvolené |
| | DMA1 channel1 global interrupt | **Enabled**, priorita 0 | prerušenia HT/TC (polovica / koniec bufferu) |
| | SysTick | Enabled, priorita 15 | `LL_mDelay` |

### Analog → ADC1
| Nastavenie | Hodnota | Prečo |
|---|---|---|
| Mode | IN1 Single-ended | mikrofón na PA0 |
| Resolution | **12 bit** (0–4095) | plné rozlíšenie |
| Data Alignment | Right | hodnota priamo ako číslo 0–4095 |
| Scan / Continuous / Discontinuous | vypnuté (*Single*) | jeden kanál, jeden prevod na každý trigger |
| **DMA Continuous Requests** | **Enable** | DMA dostáva požiadavku po každom prevode stále, nielen raz |
| Overrun | **Data overwritten** | pri pretečení sa stará hodnota prepíše (nič sa nezasekne) |
| Clock | Asynchronous, /1 | 64 MHz z PLL |
| **External Trigger Conversion Source** | **Timer 2 Trigger Out event** | ADC meria na takt TIM2 = 16 kHz (krok 4) |
| External Trigger Edge | **Rising** | |
| Rank 1 → Channel / **Sampling Time** | Channel 1 / **61.5 Cycles** | kondenzátor ADC sa stihne nabiť cez výstupný odpor mikrofónu; prevod (61.5 + 12.5) / 64 MHz ≈ 1,2 µs ≪ 62,5 µs |

> **Pozor:** v Parameter Settings sú dve podobné polia – *Sampling Time* (to je naše, Rank 1) a *Sampling Time OPAMP* (pre interný operačný zosilňovač, nepoužívame). Najprv sme omylom zmenili druhé a v kóde zostalo 1.5 cyklu.

### Timers → TIM2
| Nastavenie | Hodnota | Prečo |
|---|---|---|
| Clock Source | Internal Clock | 64 MHz z APB1 Timer clocks |
| Prescaler (PSC) | **0** | |
| Counter Mode | Up | |
| Counter Period (ARR) | **3999** | f = 64 000 000 / ((0+1)·(3999+1)) = **16 000 Hz** (vzorec RM0316, časovače) |
| auto-reload preload | Disable | predvolené |
| **Trigger Output (TRGO)** | **Update Event** | pri každom pretečení pošle impulz do ADC |

### Connectivity → USART2
| Nastavenie | Hodnota | Prečo |
|---|---|---|
| Mode | **Asynchronous** | UART; PA2/PA15 sú na doske prepojené so ST-LINK (virtuálny COM port, UM1956) |
| Hardware Flow Control | Disable | CTS/RTS netreba |
| **Baud Rate** | **921600 Bits/s** | zvuk = 16 000 × 2 B × 10 bitov ≈ 320 kbit/s; 115200 nestačí |
| Word Length / Parity / Stop Bits | 8 bit / None / 1 (**8N1**) | terminál a `pyserial` musia mať to isté |
| Data Direction | Receive and Transmit | príjem príkazov `r`/`f`, vysielanie zvuku |
| Over Sampling | 16 | predvolené |

### Čo CubeMX nevygeneruje (dopísané ručne)
CubeMX periférie len **nastaví**, nespustí. Ručne (dnes vo funkcii `audio_port_start()`, krok 10) treba:
1. kalibráciu ADC (`ADCAL`) – len pri vypnutom ADC,
2. zapnutie ADC (`ADEN`) a čakanie na `ADRDY`,
3. adresy a dĺžku DMA (`ConfigAddresses`, `SetDataLength`), povolenie prerušení HT/TC, zapnutie kanála,
4. `ADSTART` (ADC začne čakať na triggery) a spustenie TIM2 (`EnableCounter`).

---

## Postup vývoja

Kroky v poradí, ako vznikali. Každý pridáva jeden článok reťaze; ku každému je **prečo**, **čo** sa nastavilo/napísalo, **čo robí** kód, **odkiaľ** sú hodnoty a **ako sme to overili**. Úryvky kódu ukazujú stav v danom kroku (pôvodne v `main.c`); kde je kód dnes, ukazuje [krok 10](#krok-10--zabalenie-do-modulu-audio).

---

## Krok 1 – Projekt, hodiny a UART

### Prečo
Skôr než začneme so zvukom, potrebujeme **spoľahlivý kanál do PC**: na ladenie (vypisovať hodnoty) a neskôr na prenos samotného zvuku. Zároveň nastavujeme hodiny, od ktorých sa odvíja rýchlosť UART aj časovača (krok 3).

### Čo sme nastavili (.ioc)
- **Drivery LL** (Low-Layer) pre všetky periférie – tenká vrstva nad registrami, ako na cvičeniach VRS; generovanie párov `.c/.h` – každá periféria vo vlastnom súbore.
- **Hodiny:** HSI 8 MHz → /2 → PLL ×16 = **64 MHz**; APB1 /2 = **32 MHz** (max. povolené 36 MHz – datasheet); časovače na APB1 dostanú ×2 = **64 MHz**.
- **SYS → Debug: Serial Wire** – vyhradí PA13/PA14 pre programátor ST-LINK, aby ich CubeMX nepridelil inej periférii.
- **USART2:** Asynchronous, **921600 Bd**, 8N1 (8 dátových bitov, bez parity, 1 stop bit), bez flow control.
  - Prečo 921600: neskôr budeme posielať zvuk = 16 000 vzoriek/s × 2 B × 10 bitov (8 dát + štart + stop) ≈ **320 kbit/s**. Bežných 115200 by nestačilo.
  - USART2 preto, lebo práve jeho piny PA2/PA15 sú na doske pripojené k ST-LINK (UM1956).

### Kód
CubeMX vygeneruje `MX_USART2_UART_Init()` – zapne hodiny periférie, prepne PA2/PA15 do režimu alternatívnej funkcie (AF7), nastaví rýchlosť a formát. Posielanie dát píšeme sami (`usart.c`):
```c
void usart2_send_string(const char *str)
{
    while (*str)                                   // kým nie je koniec reťazca '\0'
    {
        while (!LL_USART_IsActiveFlag_TXE(USART2)); // čakaj, kým je vysielací register prázdny (TXE)
        LL_USART_TransmitData8(USART2, *str++);     // zapíš bajt do TDR → hardvér ho sám vyšle
    }
}
```
Prototyp je v `usart.h` (blok `USER CODE BEGIN Prototypes`), aby funkciu poznal aj `main.c`.

### Overenie
V `while(1)` sa každých 500 ms pošle `hello mic\r\n`; terminál (Serial Oscilloscope, COM port ST-LINK, **921600 Bd** – musí sa zhodovať s doskou, inak prichádzajú nezmysly):

![hello mic](docs/hello_mic.png)

➜ **Výsledok:** máme funkčný kanál doska → PC. Všetky ďalšie kroky ho používajú na kontrolu.

---

## Krok 2 – Tlačidlo

### Prečo
Tlačidlo bude spúšťať **nahrávanie 1 sekundy** (push-to-talk) – na nahrávanie testovacích klipov a neskôr na demo (stlačím → poviem povel → šípka). Tu len overujeme, že je správne zapojené a čítané.

### Čo sme nastavili (.ioc)
PA12 → **GPIO_Input**, **Pull-up**.
- Bez pull-up by pin pri uvoľnenom tlačidle „visel vo vzduchu“ a čítali by sa náhodné hodnoty.
- Interný pull-up rezistor (~40 kΩ na 3,3 V) drží pin v **1**; stlačenie ho spojí so zemou → **0**. Externý rezistor preto netreba.

### Kód
```c
if (!LL_GPIO_IsInputPinSet(GPIOA, LL_GPIO_PIN_12))  // stlačené = 0, preto negácia
{
    usart2_send_string("pressed\r\n");
    LL_mDelay(200);                                  // hrubá ochrana proti zákmitom (debounce)
}
```
`LL_GPIO_IsInputPinSet()` je z LL knižnice (`stm32f3xx_ll_gpio.h`) – číta register **IDR** (Input Data Register) portu A; bit 12 = aktuálna úroveň na PA12. Zákmity: kontakty tlačidla pri stlačení niekoľko ms „poskakujú“, bez oneskorenia by jedno stlačenie vyzeralo ako desiatky.

### Overenie
![pressed](docs/button_pressed.png)

➜ **Výsledok:** doska spoľahlivo rozpozná stlačenie – pripravené na spúšťanie nahrávania.

---

## Krok 3 – Časovač TIM2 na 16 kHz

### Prečo
Sieť bola trénovaná na zvuku so vzorkovaním **16 kHz** (notebook: `SAMPLE_RATE = 16000`; Nyquist → zachytí frekvencie do 8 kHz, čo pokrýva reč). ADC preto musí merať **presne každých 62,5 µs**. Softvérom (v slučke) by intervaly neboli rovnomerné – každé oneskorenie programu by skreslilo zvuk. **Hardvérový časovač** dáva presný takt nezávislý od programu: pri každom pretečení vyšle signál **TRGO**, ktorý spustí jeden prevod ADC.

### Čo sme nastavili (.ioc)
TIM2: Internal Clock, **Prescaler = 0**, **Counter Period (ARR) = 3999**, Up, **TRGO = Update Event**.

Výpočet (vzorec z referenčného manuálu **RM0316**, kapitola časovačov):
```
f = f_TIM / ((PSC + 1) · (ARR + 1)) = 64 000 000 / (1 · 4000) = 16 000 Hz
```
f_TIM = 64 MHz (Clock Configuration → APB1 Timer clocks). „−1“ preto, lebo čítač počíta od 0.

Prečo TIM2: ADC sa dá spustiť len časovačmi zo zoznamu externých triggerov ADC (RM0316, kapitola ADC). TIM2 je v ňom, je to jednoduchý voľný časovač; TIM1 (pokročilý, pre PWM motorov) necháme pre iné úlohy.

### Kód
```c
LL_TIM_EnableCounter(TIM2);   // USER CODE BEGIN 2 – LL inicializácia časovač len nastaví, nespustí
```

### Overenie
Dočasný test: počítame príznaky UPDATE (16 000 za sekundu) a po každých 16 000 pošleme `1 s`. Terminál meria **Sample Rate: 1** → presne 1 riadok za sekundu:

![1 s](docs/timer_1s.png)

➜ **Výsledok:** máme presný takt 16 kHz – „metronóm“ pre ADC.

---

## Krok 4 – ADC spúšťaný časovačom

### Prečo
Mikrofón dáva **napätie**, procesor potrebuje **čísla**. ADC (analógovo-digitálny prevodník) prevedie napätie 0–3,3 V na číslo 0–4095 (12 bitov = 2¹² úrovní) – a to vždy, keď príde TRGO z TIM2, teda 16 000× za sekundu.

### Čo sme nastavili (.ioc)
ADC1, kanál IN1 (PA0), single-ended, 12 bit, zarovnanie vpravo, externý trigger **TIM2 TRGO (nábežná hrana)**, Overrun = data overwritten, **Sampling Time = 61.5 cyklov**.
- **61.5 cyklov:** počas vzorkovania sa nabíja interný kondenzátor ADC cez výstupný odpor modulu mikrofónu. Pri 1.5 cyklu by sa nestihol nabiť → hodnoty nižšie a zašumené.
- Stíhame? Prevod trvá (61.5 + 12.5) / 64 MHz ≈ **1,2 µs**, medzi spusteniami je **62,5 µs** → veľká rezerva (12.5 cyklu na 12-bit prevod – RM0316).

### Kód – aktivácia ADC (`USER CODE BEGIN 2`)
CubeMX ADC len nakonfiguruje, zapnúť ho treba ručne. Postup a poradie sú predpísané v **RM0316, kapitola ADC** (Calibration → ADC on-off control → Starting conversions); LL funkcie len zapisujú príslušné bity:
```c
LL_ADC_StartCalibration(ADC1, LL_ADC_SINGLE_ENDED); // bit ADCAL: ADC zmeria vlastný offset a potom ho odčítava
while (LL_ADC_IsCalibrationOnGoing(ADC1));          // hardvér vynuluje ADCAL po skončení
LL_mDelay(1);                                        // po kalibrácii treba pár taktov počkať pred zapnutím
LL_ADC_Enable(ADC1);                                 // bit ADEN: zapni ADC
while (!LL_ADC_IsActiveFlag_ADRDY(ADC1));            // čakaj na príznak ADRDY = ADC pripravený
LL_ADC_REG_StartConversion(ADC1);                    // bit ADSTART: pri externom triggri ešte nemeria, len čaká na TRGO
```
Kalibrácia sa smie robiť len pri vypnutom ADC – preto je pred `Enable`. Regulátor napätia ADC už zapína vygenerovaný `MX_ADC1_Init()`.

### Overenie
Dočasný test: po príznaku **EOC** (End Of Conversion) prečítame výsledok a každú 1600. vzorku pošleme do terminálu (16 000 / 1600 = 10 hodnôt/s). Hodnoty okolo **~1500** = DC offset mikrofónu 1,25 V (1,25 / 3,3 · 4095 ≈ 1551); menia sa so zvukom; **Sample Rate: 10** potvrdzuje 16 kHz:

![ADC](docs/adc_values.png)

➜ **Výsledok:** máme skutočné vzorky zvuku v presnom takte. Zapojenie mikrofónu je overené.

---

## Krok 5 – DMA a dvojitý buffer

### Prečo
V kroku 4 procesor čakal na **každú** vzorku sám. Kým by robil niečo iné (posielal dáta, počítal spektrogram), vzorky by sa strácali. **DMA** (Direct Memory Access) je samostatný „prenášač“ v čipe: po každom prevode presunie výsledok z registra ADC (DR) do poľa v RAM **bez procesora**. Procesor dostane len upozornenie, že je pripravený kus dát.

### Čo sme nastavili (.ioc)
ADC1 → DMA Settings: DMA1 Channel 1, Peripheral → Memory, **Mode = Circular**, Half Word / Half Word (12-bit výsledok sa nezmestí do 1 bajtu), inkrement pamäte; prerušenie DMA1 Channel1 v NVIC.
- **Circular:** po poslednom prvku DMA samo pokračuje od začiatku → nepretržitý tok (v režime Normal by sa po jednom prechode zastavilo).
- **Dvojitý buffer (ping-pong):** pole `adc_buf[512]` má dve polovice. Po naplnení 1. polovice príde prerušenie **HT** (Half Transfer), po 2. polovici **TC** (Transfer Complete). Procesor vždy spracúva tú polovicu, do ktorej DMA práve **nezapisuje** → dáta sa neprepíšu počas čítania.
```
DMA:  [ píše 0–255 ] → HT → [ píše 256–511 ] → TC → [ píše 0–255 ] → ...
CPU:                 číta 0–255             číta 256–511
```
- **Prečo 512:** polovica = 256 vzoriek = **16 ms** zvuku → toľko času má procesor na spracovanie jednej polovice. Celé pole = 1 KB z 12 KB RAM. Buffer sa prejde 16 000 / 512 = **31,25×/s**.

### Kód
`USER CODE BEGIN 2` – po zapnutí ADC, pred `StartConversion` (aby DMA bolo pripravené skôr, než príde prvá vzorka). LL inicializácia nastaví smer a veľkosti, ale **adresy a dĺžku** musíme zadať sami (pole je naše):
```c
LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
        LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),  // odkiaľ: register DR
        (uint32_t)adc_buf,                                         // kam: naše pole
        LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, ADC_BUF_LEN);          // koľko prvkov
LL_DMA_EnableIT_HT(DMA1, LL_DMA_CHANNEL_1);                         // prerušenie v polovici
LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_1);                         // prerušenie na konci
LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);
```
Obsluha prerušenia (`stm32f3xx_it.c`, súbor so všetkými obsluhami prerušení). Príznaky sa **musia vynulovať**, inak by sa prerušenie volalo stále dokola:
```c
if (LL_DMA_IsActiveFlag_HT1(DMA1)) { LL_DMA_ClearFlag_HT1(DMA1); half_ready = 1; }
if (LL_DMA_IsActiveFlag_TC1(DMA1)) { LL_DMA_ClearFlag_TC1(DMA1); full_ready = 1; }
```
Premenné sú `volatile` – menia sa v prerušení, kompilátor ich nesmie „optimalizovať“ (načítať raz a ďalej nečítať).

### Overenie
Raz za sekundu počet TC a vzorka `adc_buf[0]`. Hodnoty **31/32** (priemer 31,25) potvrdzujú správnu rýchlosť. Procesor pritom celú sekundu stojí v `LL_mDelay` – a žiadna vzorka sa nestratí, lebo prácu robí DMA:

![DMA](docs/dma_tc.png)

➜ **Výsledok:** nepretržitý tok vzoriek do RAM bez záťaže procesora.

---

## Krok 6 – Odstránenie DC zložky a prevod na int16

### Prečo
ADC dáva 0–4095 s tichom okolo ~1500 (mikrofón kmitá okolo 1,25 V). Sieť však bola trénovaná na **int16 so znamienkom**: ticho = 0, zvuk kmitá okolo nuly (notebook: `int16 / 32768`). Ak by sme poslali surové hodnoty, spektrogram by mal obrovskú zložku na 0 Hz a iný rozsah – sieť by dostala iný vstup než pri tréningu.

### Čo robíme
1. **Odčítanie offsetu** – offset sa **zmeria** ako priemer prvého plného bufferu. Priemer zvukového kmitania je 0, takže priemer vzoriek = jednosmerná (DC) zložka. Nezávisí to od konkrétneho modulu ani presného napájania (namiesto napevno 1551).
2. **12 bit → 16 bit:** násobenie **16** (= 2⁴). Pozn.: `* 16` namiesto `<< 4`, lebo posun záporného čísla vľavo je v jazyku C nedefinované správanie.
3. **Saturácia** na −32768…32767 – poistka proti pretečeniu. Rozsah podľa potlače modulu (*Output 2 Vpp max*): 0,25–2,25 V → ADC ≈ 310–2790 → po prevode ≈ ±20 000 → rezerva je.

### Kód
V prerušení DMA sa nastaví **len príznak** (prerušenie má byť čo najkratšie); spracovanie prebieha v hlavnej slučke – rovnaký princíp ako callback pri I2C v zadaní 5.

Funkcia prevodu (`USER CODE BEGIN 0`):
```c
static void process_half(const uint16_t *src, int16_t *dst, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
    {
        int32_t s = ((int32_t)src[i] - dc_offset) * 16;  // posun do nuly + 12→16 bit
        if (s > 32767)  s = 32767;                       // saturácia
        if (s < -32768) s = -32768;
        dst[i] = (int16_t)s;
    }
}
```
Meranie offsetu (koniec `USER CODE BEGIN 2`):
```c
while (!full_ready);                 // počkaj na prvý plný buffer
full_ready = 0;
uint32_t sum = 0;
for (uint32_t i = 0; i < ADC_BUF_LEN; i++) sum += adc_buf[i];
dc_offset = sum / ADC_BUF_LEN;       // priemer = DC zložka
```
Hlavná slučka: podľa príznaku vyberie hotovú polovicu (`adc_buf[0]` alebo `adc_buf[256]`) a prevedie ju do `pcm[256]`. `LL_mDelay` tu už nie je – blokoval by spracovanie, ktoré musí prebehnúť každých 16 ms.

### Overenie
Raz za sekundu offset a min/max prevedeného signálu: offset **1499** (≈ 1,21 V), ticho ≈ **±3500** symetricky okolo 0 (offset je odčítaný správne), reč až ≈ **±21 000** bez orezania:

![PCM](docs/pcm_minmax.png)

Pozn.: šum v tichu (~−19 dBFS v špičke) je oveľa vyšší než pri nahrávkach z telefónu – AGC mikrofónu v tichu zvýši zosilnenie. Dôležité pre prah skriptu na orezávanie (`convert_audio.py`, predvolene −50 dBFS je pre dosku príliš nízko).

➜ **Výsledok:** zvuk v rovnakom formáte, aký očakáva sieť (int16, 16 kHz, stred v nule).

---

## Krok 7 – Prenos zvuku do PC a uloženie `.wav`

### Prečo
Doteraz sme videli len čísla. Teraz chceme zvuk z dosky **počuť** – overiť, že reťaz funguje bez skreslenia, orezania a cvakania, a vidieť, aký šum mikrofón reálne má. Zároveň takto vznikajú nahrávky z dosky v rovnakom formáte ako dataset (16 kHz, int16, mono) – na test modelu na skutočnom hardvéri.

### Ako to funguje (protokol)
1. Python skript (`tools/record.py`) pošle na dosku znak **`r`**.
2. Doska po prijatí `r` pošle nasledujúce **3 s** zvuku ako **surové bajty**: 48 000 vzoriek × 2 B = 96 000 B. *(Od kroku 8 je `REC_SAMPLES = 16000`, t. j. 1 s – `tools/record.py` je nastavený na `SECONDS = 1`.)*
3. Skript prijme presne 96 000 B a uloží `rec.wav`.

**Prečo na príkaz a nie nepretržite:** synchronizácia. Keby PC začalo čítať nepretržitý tok uprostred vzorky (od druhého bajtu), všetky dvojice bajtov by boli posunuté a namiesto zvuku by bol šum. Skript preto najprv vyprázdni prijímací buffer a až potom pošle `r` → prvý prijatý bajt je určite začiatok vzorky.

**Prečo surové bajty a nie text (`sprintf`):** text by bol ~3× dlhší (napr. `-12345\r\n` = 8 B namiesto 2 B) a nestíhal by sa preniesť.

**Stíhame?** Polovica bufferu = 512 B × 10 bitov / 921 600 Bd ≈ **5,6 ms**, ďalšia polovica je hotová o **16 ms** → rezerva takmer 3×.

Obe strany sa musia zhodovať (inak vznikne nezmysel):

| | Doska | Skript |
|---|---|---|
| rýchlosť, formát | USART2 921600, 8N1 | `serial.Serial("COM3", 921600)` |
| príkaz | čaká `'r'` | posiela `b"r"` |
| dĺžka | `REC_SAMPLES` = 48 000 | `N = 16000 * 3` |
| formát vzorky | int16 little-endian | `dtype="<i2"` |
| vzorkovanie | TIM2 16 kHz | `setframerate(16000)` |

### Kód na doske
Funkcia na posielanie podľa dĺžky (`usart.c`) – `usart2_send_string` končí na bajte 0, ale vo zvuku sú nuly bežné:
```c
void usart2_send_bytes(const uint8_t *data, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        while (!LL_USART_IsActiveFlag_TXE(USART2));
        LL_USART_TransmitData8(USART2, data[i]);
    }
}
```
Hlavná slučka (`main.c`):
```c
if (LL_USART_IsActiveFlag_ORE(USART2)) LL_USART_ClearFlag_ORE(USART2);  // pretečenie príjmu by blokovalo ďalšie bajty

if (LL_USART_IsActiveFlag_RXNE(USART2) && LL_USART_ReceiveData8(USART2) == 'r')
    rec_left = REC_SAMPLES;                     // RXNE = prišiel bajt; 'r' → začni nahrávať

if (half_ready) { half_ready = 0; src = &adc_buf[0]; }
if (full_ready) { full_ready = 0; src = &adc_buf[ADC_BUF_LEN / 2]; }

if (src)
{
    process_half(src, pcm, ADC_BUF_LEN / 2);    // krok 6: offset + int16
    if (rec_left)
    {
        uint32_t n = (rec_left < ADC_BUF_LEN / 2) ? rec_left : ADC_BUF_LEN / 2;  // posledná časť je kratšia (48 000 nie je násobok 256)
        usart2_send_bytes((const uint8_t *)pcm, n * 2);                          // int16 = 2 bajty
        rec_left -= n;
    }
}
```
**Poradie bajtov:** Cortex-M je **little-endian** – int16 je v pamäti uložený nižším bajtom napred a v tomto poradí ide aj do UART; v Pythone preto `'<i2'`.

### Kód v PC
`tools/record.py` (pyserial + numpy + modul `wave`): odpočítavanie 3-2-1, vyprázdnenie bufferu, poslanie `r`, prijatie 96 000 B, prevod `np.frombuffer(data, "<i2")`, uloženie WAV (mono, 16 bit, 16 kHz). Pred spustením treba zatvoriť terminál – COM port môže mať otvorený len jeden program.

### Overenie
`Saved rec.wav: 48000 samples, min -15040, max 18960` – správny počet vzoriek, hodnoty symetricky okolo nuly. V nahrávke je zreteľne počuť hlas, v pozadí jemný šum (AGC mikrofónu).

➜ **Výsledok:** celá reťaz mikrofón → ADC → DMA → int16 → UART → `.wav` funguje.

---

## Krok 8 – Nahrávanie 1 s po stlačení tlačidla

### Prečo
Dataset tímu má klipy presne **1 s = 16 000 vzoriek** (`convert_audio.py`, notebook `NUM_SAMPLES = 16000`). Potrebujeme rovnaké klipy nahraté **cez dosku** – na overenie, ako model funguje s naším mikrofónom (dataset bol nahraný na telefóny, mikrofón MAX9814 s AGC znie inak). Tlačidlo je pohodlnejšie než príkaz z PC: stlačím → poviem slovo → súbor je uložený. Rovnaké stlačenie neskôr spustí rozpoznávanie na deme.

### Čo sa zmenilo na doske
- `REC_SAMPLES = 16000` (1 s, ako v datasete; v skripte `N = 16000` – protokol sa musí zhodovať).
- Nahrávanie spúšťa **stlačenie tlačidla** PA12 (príkaz `'r'` z PC ostáva funkčný).
- **Ochrana proti zákmitom bez `LL_mDelay`:** tlačidlo sa číta raz pri spracovaní každej polovice bufferu, t. j. každých **16 ms** – prirodzený „časovač“. Nové nahrávanie je povolené (`armed`), len ak bolo tlačidlo **4× za sebou uvoľnené** (~64 ms) a predchádzajúce nahrávanie skončilo. Zákmity pri stlačení aj uvoľnení tak nespustia druhé nahrávanie.

```c
static uint8_t released_cnt = 0, armed = 0;
uint8_t pressed = !LL_GPIO_IsInputPinSet(GPIOA, LL_GPIO_PIN_12);  // pull-up: stlačené = 0

if (!pressed)
{
    if (released_cnt < 4) released_cnt++;   // uvoľnené ~64 ms → pripravené
    else armed = 1;
}
else
{
    released_cnt = 0;
    if (armed && rec_left == 0)             // nové stlačenie a neprebieha nahrávanie
    {
        rec_left = REC_SAMPLES;             // spusti 1 s nahrávania (posielanie ako v kroku 7)
        armed = 0;
    }
}
```
`static` – hodnoty sa zachovajú medzi prechodmi slučky.

### Kód v PC
`tools/record_clips.py <trieda>` – v slučke čaká na 32 000 B (1 s), uloží `clips/<trieda>/<trieda>_000.wav`, `_001` … až do Ctrl+C. Každá trieda (forward, backward, left, right, …) do vlastného priečinka – rovnaká štruktúra ako dataset.

### Overenie
```
[test] Stlac tlacidlo a povedz slovo...
  Saved clips\test\test_014.wav  min -15584 max 15840
```
Jedno stlačenie = jeden súbor so slovom (ticho má úroveň ≈ ±3500, reč ≈ ±15 000).

**Zistené problémy:**
- Nahrávania sa spúšťali samy, aj keď sa tlačidla nikto nedotkol. **Hlavná príčina:** PA12 sa pri jednom z generovaní stratil z `.ioc` – pin nebol nastavený ako vstup s **pull-up**, „visel vo vzduchu“ a čítal náhodné 0/1. Riešenie: v CubeMX PA12 → GPIO_Input + Pull-up (pozri [nastavenia CubeMX](#kompletné-nastavenia-v-cubemx-ioc)).
- 4-pinové tlačidlo má vnútri dvojice pinov spojené natrvalo. Ak sú oba vodiče na jednej dvojici, tlačidlo je „stlačené“ stále → nahrávania sa spúšťajú sami. Riešenie: vodiče na **diagonálne** piny (vždy rôzne dvojice).
- Hodnota **−24 000** = (0 − 1499) · 16 → ADC na 0 V, signál orezaný. Príčina: cvaknutie tlačidla na tom istom breadboarde sa prenesie do mikrofónu ako silný úder. Riešenie: tlačidlo ďalej od mikrofónu, prípadne oneskoriť začiatok nahrávania o ~100 ms.

➜ **Výsledok:** nahrávanie klipov z dosky vo formáte datasetu jedným stlačením.

---

## Krok 9a – Log-spektrum jedného rámca na MCU a porovnanie s Pythonom

### Prečo
Sieť sa nepozerá na zvuk, ale na **log-spektrogram**: 61 rámcov po 512 vzoriek (posun 256), z každého spektrum s 257 frekvenciami. Na finálnej doske ho bude počítať MCU. Ak by sa výpočet na MCU **čo i len trochu líšil** od Pythonu pri tréningu (iné okno, mierka, normalizácia FFT), sieť by dostala „cudzie“ príznaky a mýlila by sa, hoci by všetko „fungovalo“. Preto najprv overíme najrizikovejšiu časť – **jeden rámec** – a porovnáme čísla.

Celý spektrogram sa na F303K8 nezmestí (12 KB RAM: 1 s zvuku = 32 KB, spektrogram int8 = 15,7 KB), jeden rámec áno (~6 KB). Modul `spectro.c` nezávisí od periférií → prenesie sa na finálnu dosku bez zmeny.

### Čo sa počíta (parametre z notebooku tímu – `make_features` a JSON metadáta)
1. 512 vzoriek int16 → `/ 32768` → rozsah −1…1 (ako `tf.audio.decode_wav`);
2. **periodické Hannovo okno** `0.5 − 0.5·cos(2πn/512)` – plynulo stlmí okraje rámca; bez neho by ostrý zlom na okrajoch vytvoril v spektre falošné frekvencie;
3. **FFT 512**, bez normalizácie (ako `tf.signal.stft`);
4. **modul** `|X[k]|` – amplitúda každej frekvencie; len 257 hodnôt (0…8 kHz), zvyšok je pri reálnom signáli symetrický;
5. **`log1p`** = log(1 + x) – stlačí veľký rozsah amplitúd (podobne ako vnímanie ucha).

### FFT
CMSIS-DSP (`arm_rfft_fast_f32`) vo verzii z balíka F3 pri inicializácii pripojí tabuľky pre všetky veľkosti FFT (desiatky KB) – na 64 KB Flash F303K8 riziko. Preto vlastná **radix-2 FFT (Cooley–Tukey)** v `spectro.c`: (1) preusporiadanie podľa bitovo obráteného indexu, (2) „motýlikové“ operácie, ktoré spájajú FFT dĺžky N/2 na N. Definícia `X[k] = Σ x[n]·e^(−j2πkn/N)` je rovnaká ako v numpy/TensorFlow. Na finálnej doske sa nahradí CMSIS-DSP (rýchlejšie, s tabuľkami).

### Protokol a kód
PC pošle `'f'` → doska zloží rámec z **dvoch po sebe idúcich polovíc** bufferu (2 × 256 = 512), vypočíta spektrum a pošle: 512 × int16 (vzorky) | 257 × float32 (spektrum) | uint32 (čas). Python (`tools/verify_fft.py`) vypočíta spektrum **z tých istých vzoriek** cez numpy a porovná.

```c
if (f_req)
{
    memcpy(&frame[f_fill], pcm, sizeof(pcm));   // pridaj 256 vzoriek
    f_fill += ADC_BUF_LEN / 2;
    if (f_fill >= SPEC_N)                       // rámec 512 je kompletný
    {
        uint32_t t0 = DWT->CYCCNT;
        spectro_frame(frame, spec);             // Hann → FFT → |X| → log1p
        uint32_t cyc = DWT->CYCCNT - t0;        // počet taktov výpočtu
        usart2_send_bytes((const uint8_t *)frame, sizeof(frame));
        usart2_send_bytes((const uint8_t *)spec,  sizeof(spec));
        usart2_send_bytes((const uint8_t *)&cyc,  sizeof(cyc));
        f_req = 0;
    }
}
```
**Meranie času:** DWT (Data Watchpoint and Trace) – blok jadra Cortex-M4; register `CYCCNT` sa zvyšuje každý takt (64 MHz). Čas = rozdiel / 64 000 000.

### Overenie
```
Frame: min -2512 max 1968
Spektrum: max 0.9714 (bin 2 = 62 Hz)
Max rozdiel MCU vs Python: 1.21e-07 (bin 126)
OK - zhoda
Cas vypoctu na MCU: 948399 cyklov = 14.82 ms (rozpocet: 16 ms na ramec)
```
![FFT](docs/fft_compare.png)

- **Rozdiel 1,2·10⁻⁷** = presnosť float32 → výpočet na MCU je **zhodný** s Pythonom (krivky na grafe sa prekrývajú).
- **Čas 14,8 ms** – tesne pod 16 ms (posun rámca). Na nepretržité spracovanie v reálnom čase je to na hrane; spomaľuje hlavne výpočet `cosf`/`sinf` pri každom volaní. Rezerva: predpočítané tabuľky okna a twiddle faktorov alebo CMSIS-DSP na finálnej doske. Pri režime „stlač tlačidlo“ (1 s klip → 61 rámcov) by to aj teraz trvalo ≈ 0,9 s po nahraní – prijateľné.

➜ **Výsledok:** jadro predspracovania pre sieť (Hann → FFT → `log1p`) je na MCU overené proti referencii.

---

## Krok 10 – Zabalenie do modulu `audio`

### Prečo
Po kroku 9a bola celá logika v `main.c` – na prenos do iného projektu (finálna doska kolegov) by ju bolo treba vyberať po kúskoch a rozumieť každému riadku. Preto sme kód **nezmenili, ale presunuli do funkcií**: logika do `audio.c`, hardvér do `audio_port_f3.c`. Správanie je rovnaké – overené znova cez `record.py`, `record_clips.py` a `verify_fft.py`.

### Čo sa kam presunulo
| Čo robí | Predtým (kroky 4–8) | Teraz |
|---|---|---|
| Buffery `adc_buf`, `pcm`, príznaky polovíc | `main.c` · globálne premenné (PV) | `audio.c` · `static` (zvonka neviditeľné) |
| Kalibrácia, zapnutie ADC, DMA, štart TIM2 | `main.c` · USER CODE 2 | `audio_port_f3.c` · **`audio_port_start(buf, len)`** |
| Príznaky HT/TC v prerušení | `stm32f3xx_it.c` · `half_ready = 1` / `full_ready = 1` | `stm32f3xx_it.c` volá **`audio_port_dma_irq()`** → tá volá **`audio_on_dma(0/1)`** v `audio.c` |
| Meranie DC offsetu | `main.c` · USER CODE 2 | `audio.c` · **`audio_init()`** |
| Výber hotovej polovice + `process_half` (−offset, ×16, saturácia) | `main.c` · USER CODE 0 a 3 | `audio.c` · **`audio_poll()`** |
| Ochrana tlačidla proti zákmitom | `main.c` · USER CODE 3 | `audio.c` · `update_button()` + **`audio_button_pressed()`** |
| Čítanie pinu PA12 | `main.c` · USER CODE 3 | `audio_port_f3.c` · **`audio_port_button_raw()`** |
| Príkazy `r`/`f`, nahrávanie do PC, test spektra | `main.c` | ostali v `main.c` (testovacia aplikácia) |
| Počítadlo stratených blokov | – | `audio.c` · **`audio_overruns()`** (nové) |

Premenované: `half_ready` / `full_ready` → pole `ready[0]` / `ready[1]` (prerušenie potom zapíše len `ready[half] = 1`); `ADC_BUF_LEN` → `BUF_LEN` = `2 × AUDIO_BLOCK` = 512.

Príklad – meranie offsetu predtým a teraz (rovnaká logika):
```c
/* predtým: main.c, USER CODE 2 */        /* teraz: audio.c */
/* ... 13 riadkov spustenia HW ... */      void audio_init(void)
LL_TIM_EnableCounter(TIM2);                {
while (!full_ready);                           audio_port_start(adc_buf, BUF_LEN);
full_ready = 0;                                while (!ready[1]);
uint32_t sum = 0;                              uint32_t sum = 0;
for (i = 0; i < ADC_BUF_LEN; i++)              for (i = 0; i < BUF_LEN; i++)
    sum += adc_buf[i];                             sum += adc_buf[i];
dc_offset = sum / ADC_BUF_LEN;                 dc_offset = sum / BUF_LEN;
half_ready = 0;                                ready[0] = ready[1] = 0;
                                               overruns = 0;
                                           }
```

### Výsledný `main.c`
```c
/* USER CODE BEGIN 2 */
audio_init();                                   // ADC + DMA + TIM2, zmeranie offsetu

/* USER CODE BEGIN 3 */
/* príkazy z PC 'r' / 'f' – ako v krokoch 7 a 9a */
const int16_t *blk = audio_poll();              // 256 nových vzoriek alebo NULL
if (blk)
{
    if (audio_button_pressed() && rec_left == 0) rec_left = REC_SAMPLES;
    if (f_req)    { /* 2 bloky → rámec 512 → spectro_frame → UART */ }
    if (rec_left) { /* blk → UART (nahrávanie do PC) */ }
}
```
A v `stm32f3xx_it.c`, v `DMA1_Channel1_IRQHandler`: jediný riadok `audio_port_dma_irq();`.

### Tri vrstvy
```
main.c            aplikácia (tu: nahrávanie do PC a test spektra; u kolegu: model a displej)
   │ volá
audio.h           dohoda: audio_init, audio_poll, audio_button_pressed, audio_overruns
audio.c           logika: dvojitý buffer, offset, int16, tlačidlo – žiadny register
   │ audio_port.h (3 funkcie)
audio_port_f3.c   hardvér F303: ADC1, DMA1 Ch1, TIM2, PA12     ← jediné, čo sa mení pre iný čip
audio_port_f4.c   hardvér F411: ADC1, DMA2 Stream0, TIM2, PC13
```
Ak zvuk nefunguje, chyba je v module audio alebo v `audio_port_*.c`; ak zvuk funguje a výsledok nie, chyba je ďalej v reťazi (spektrum, model, displej).

### Súbory
| Súbor | Čo robí | Pri prenose na iný čip |
|---|---|---|
| `Core/Inc/audio.h`, `Core/Src/audio.c` | rozhranie a logika: dvojitý buffer, meranie DC offsetu, prevod na int16, tlačidlo s ochranou proti zákmitom, počítadlo stratených blokov | **kopírovať bez zmeny** |
| `Core/Inc/audio_port.h` | rozhranie hardvérovej vrstvy (3 funkcie) | kopírovať bez zmeny |
| `Core/Src/audio_port_f3.c` | hardvér STM32F303: kalibrácia + zapnutie ADC, DMA1 Channel1, TIM2, PA12 | **nahradiť** `audio_port_f4.c` |
| `port/audio_port_f4.c` | **šablóna** pre STM32F411RE: DMA2 Stream0, bez kalibrácie, tlačidlo B1 (PC13) | skopírovať do `Core/Src/` projektu F4 |
| `Core/Inc/spectro.h`, `Core/Src/spectro.c` | log-spektrum rámca 512 (Hann → FFT → `log1p`), overené proti numpy | kopírovať bez zmeny (neskôr FFT → CMSIS-DSP) |
| `Core/Src/main.c` | **testovacia aplikácia**: nahrávanie do PC (`'r'`/tlačidlo), overenie spektra (`'f'`) | nekopírovať – len ukážka použitia |
| `tools/*.py` | `record.py`, `record_clips.py`, `verify_fft.py` – PC strana | používať tak, ako sú |

`port/audio_port_f4.c` je mimo `Core/Src`, aby sa v projekte F303 neprekladal.

### Rozhranie (`audio.h`)
```c
void           audio_init(void);            // raz po MX_..._Init(): spustí ADC/DMA/TIM, zmeria offset (~32 ms)
const int16_t *audio_poll(void);            // nový blok 256 × int16 (16 ms zvuku) alebo NULL
uint8_t        audio_button_pressed(void);  // 1 = nové stlačenie (raz na stlačenie)
uint32_t       audio_overruns(void);        // počet stratených blokov – má byť 0
uint16_t       audio_dc_offset(void);       // zmeraný offset (~1500)
```
**Záruky (kontrakt):** blok má vždy `AUDIO_BLOCK` = 256 vzoriek, 16 kHz, mono, int16, stred v nule – rovnaký formát ako dataset (`int16 / 32768` v notebooku). Bloky idú za sebou bez medzier. Blok je platný do ďalšieho volania `audio_poll()` a treba ho spracovať do **16 ms**; ak CPU nestihne (napr. dlhý výpočet modelu), zvýši sa `audio_overruns()`.

Použitie v `main.c`:
```c
/* USER CODE BEGIN Includes */
#include "audio.h"
/* USER CODE BEGIN 2 */
audio_init();
/* USER CODE BEGIN 3 */
const int16_t *blk = audio_poll();
if (blk)
{
    /* napr.: skopíruj do bufferu 1 s (16 000 vzoriek) -> spektrogram -> model */
    if (audio_button_pressed()) { /* začni nahrávať povel */ }
}
```
A v obsluhe prerušenia DMA (`stm32xxxx_it.c`), blok `USER CODE`:
```c
audio_port_dma_irq();
```

### Obsadené prostriedky (pozor na konflikty s displejom/LED)
| | F303K8 (táto doska) | F411RE (šablóna) |
|---|---|---|
| mikrofón | PA0 = A0, ADC1_IN1 | PA0 = A0, ADC1_IN0 |
| časovač | TIM2 (TRGO) | TIM2 (TRGO) |
| DMA | DMA1 Channel1 | DMA2 Stream0 Channel0 |
| tlačidlo | PA12 = D2, pull-up | PC13 = modré B1 |
| UART (len testy/nahrávanie) | USART2 PA2/PA15 | USART2 PA2/PA3 |
| RAM | 1 KB buffer + 0,5 KB blok | rovnako |

### Prenos na NUCLEO-F411RE – postup
1. **CubeMX** podľa hlavičky v `port/audio_port_f4.c`: ADC1 IN0 s triggrom TIM2 TRGO (rising), DMA Continuous Requests, DMA2 Stream0 Circular Half Word + prerušenie, TIM2 PSC = 0 a **ARR = f_TIM / 16 000 − 1** (f_TIM z Clock Configuration: 84 MHz → 5249, 100 MHz → 6249), PC13 ako GPIO_Input. Drivery LL.
2. Skopírovať `audio.h`, `audio_port.h`, `spectro.h` → `Core/Inc`; `audio.c`, `spectro.c`, `port/audio_port_f4.c` → `Core/Src`.
3. Do `DMA2_Stream0_IRQHandler` pridať `audio_port_dma_irq();`, do `main.c` `audio_init()` a `audio_poll()`.
4. **Overiť** (šablóna F4 je preložená s LL knižnicou F4, ale na doske netestovaná):
   - `audio_dc_offset()` ≈ 1500 (pri MAX9814 a 3,3 V) – ADC meria;
   - za 1 s príde **62–63 blokov** (16 000 / 256 = 62,5) – časovač je na 16 kHz;
   - `audio_overruns()` = 0;
   - nahratie cez `tools/record.py` (po pridaní UART ako v `main.c` tohto projektu) – hlas znie normálne (nie nižšie/rýchlejšie).

**Rozdiely F3 → F4, ktoré šablóna už rieši:** F4 nemá kalibráciu ADC (`ADCAL`); ADC obsluhuje DMA2 Stream0 namiesto DMA1 Channel1 (príznaky `HT0/TC0`, obsluha `DMA2_Stream0_IRQHandler`); externý trigger sa povolí cez `LL_ADC_REG_StartConversionExtTrig`; vzorkovacie časy F4 sú 3/15/28/56/84/… cyklov (61.5 neexistuje → 84).

---

## Ďalšie kroky
- [x] UART do PC
- [x] tlačidlo
- [x] TIM2 → 16 kHz trigger pre ADC
- [x] ADC + DMA (circular, dvojitý buffer)
- [x] odstránenie DC zložky, prevod na int16
- [x] streamovanie int16 do PC + Python skript na uloženie `.wav`
- [x] nahrávanie 1 s po stlačení tlačidla (testovacie klipy z dosky)
- [ ] test modelu na klipoch z dosky (`convert_audio.py` s prahom ~ −20…−25 dBFS → model)
- [x] log-spektrum jedného rámca na MCU (Hann → FFT 512 → `log1p`) + porovnanie s Pythonom
- [x] modul `audio` (rozhranie nezávislé od čipu) + šablóna pre F411RE
- [ ] na finálnej doske: log-spektrogram (Hann → FFT 512 → `log1p`) + orezanie slova ako v `convert_audio.py`