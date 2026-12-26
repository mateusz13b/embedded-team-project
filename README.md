# Audio acquisition – vetva `audio_branch`

Časť tímového projektu (rozpoznávanie hlasových povelov na STM32). Táto vetva zabezpečuje **snímanie zvuku z mikrofónu**, jeho prevod na 16 kHz / 16-bit PCM a posielanie do PC cez UART (zber datasetu).

![Setup](docs/setup.jpg)

## Hardvér

| Súčiastka | Model |
|---|---|
| Doska | NUCLEO-F303K8 (STM32F303K8T6, 64 KB Flash, 12 KB RAM) |
| Mikrofón | MAX9814 – elektretový mikrofón s AGC zosilňovačom, analógový výstup |
| Tlačidlo | bežné tlačidlo (push button) |

## Zapojenie

| Odkiaľ | Kam (Nucleo) | Pin MCU | Funkcia |
|---|---|---|---|
| MAX9814 **Out** | **A0** | PA0 | ADC1_IN1 – analógový signál |
| MAX9814 **Vdd** | **3V3** | – | napájanie (3,3 V, aby výstup ostal v rozsahu ADC 0–3,3 V) |
| MAX9814 **GND** | **GND** | – | spoločná zem |
| MAX9814 **Gain**, **AR** | nezapojené | – | Gain voľný → zosilnenie 60 dB (podľa potlače na module) |
| Tlačidlo – strana 1 | **D2** | PA12 | GPIO vstup s pull-up |
| Tlačidlo – strana 2 | **GND** | – | stlačenie stiahne PA12 na 0 |
| UART | cez USB (ST-LINK VCP) | PA2 (TX), PA15 (RX) | USART2 – prepojené na doske, bez káblov |

Mapovanie pinov Nucleo ↔ MCU podľa používateľskej príručky UM1956 (Nucleo-32).

## Krok 1 – Projekt v CubeMX a UART

**Nastavenia (.ioc):**
- Toolchain: STM32CubeIDE, všetky drivery **LL** (RCC, GPIO, DMA, ADC, USART), generovanie párov `.c/.h` pre periférie.
- **Hodiny:** HSI 8 MHz → /2 → PLL ×16 = **64 MHz** SYSCLK; AHB /1 = 64 MHz; APB1 /2 = **32 MHz** (max. 36 MHz); časovače APB1 = 64 MHz; APB2 = 64 MHz.
- **SYS:** Debug = Serial Wire (PA13/PA14 vyhradené pre ST-LINK).
- **USART2:** Asynchronous, **921600 Bd**, 8N1, bez flow control. PA2 = TX, PA15 = RX (AF7).
  - Prečo 921600: zvuk 16 000 vzoriek/s × 2 B × 10 bitov (8 dát + štart + stop) ≈ 320 kbit/s → 115200 nestačí.
- **ADC1:** kanál IN1 na PA0 (pripravené pre ďalšie kroky).

**Kód:** v `usart.c` funkcia na odoslanie reťazca – čaká na príznak **TXE** (vysielací register prázdny) a zapíše bajt do **TDR**:
```c
void usart2_send_string(const char *str)
{
    while (*str)
    {
        while (!LL_USART_IsActiveFlag_TXE(USART2));
        LL_USART_TransmitData8(USART2, *str++);
    }
}
```

**Overenie:** v `main.c` sa každých 500 ms posiela `hello mic\r\n`. Terminál (Serial Oscilloscope, COM port ST-LINK, **921600 Bd**):

![hello mic](docs/hello_mic.png)

## Krok 2 – Tlačidlo

**Nastavenia (.ioc):** PA12 → **GPIO_Input**, **Pull-up**.
Pull-up drží pin v log. 1, keď je tlačidlo uvoľnené (inak by vstup „visel vo vzduchu“). Stlačenie spojí PA12 s GND → log. 0.

**Kód** (`main.c`, `USER CODE BEGIN 3`):
```c
if (!LL_GPIO_IsInputPinSet(GPIOA, LL_GPIO_PIN_12))
{
    usart2_send_string("pressed\r\n");
    LL_mDelay(200);   // ochrana proti zákmitom (debounce)
}
```
`LL_GPIO_IsInputPinSet()` je z LL knižnice (`stm32f3xx_ll_gpio.h`) – číta vstupný register **GPIOx->IDR** a vráti 1, ak je pin v log. 1. Negácia `!` → podmienka platí pri stlačení.

**Overenie:** pri držaní tlačidla prichádza `pressed` každých 200 ms:

![pressed](docs/button_pressed.png)

## Krok 3 – Časovač TIM2 (16 kHz)

Vzorkovacia frekvencia **16 kHz** (podľa notebooku tímu, `SAMPLE_RATE = 16000`; Nyquist → zachytí reč do 8 kHz). ADC musí merať v presne rovnakých intervaloch, preto ho spúšťa hardvérový časovač, nie softvér.

**Nastavenia (.ioc):** TIM2 → Clock Source: Internal Clock, **Prescaler = 0**, **Counter Period (ARR) = 3999**, Counter Mode Up, **TRGO = Update Event**, driver LL.

Výpočet (RM0316, kapitola časovačov):
f = f_TIM / ((PSC + 1) · (ARR + 1)) = 64 000 000 / (1 · 4000) = **16 000 Hz**
(f_TIM = 64 MHz z Clock Configuration – APB1 Timer clocks).

TIM2 je voľný časovač na všeobecné použitie a jeho TRGO patrí medzi externé spúšťače ADC1 (RM0316, kapitola ADC).

**Kód:** `LL_TIM_EnableCounter(TIM2);` v `USER CODE BEGIN 2` (LL inicializácia časovač nespúšťa).

**Overenie:** počítanie príznakov UPDATE – po 16 000 pretečeniach sa pošle `1 s`. Terminál ukazuje **Sample Rate: 1** → presne 1 riadok za sekundu:

![1 s](docs/timer_1s.png)

## Krok 4 – ADC spúšťaný časovačom

**Nastavenia (.ioc):** ADC1, kanál IN1 (PA0), single-ended, 12 bit (0–4095), zarovnanie vpravo, externý trigger **TIM2 TRGO (rising edge)**, Overrun = data overwritten, **Sampling Time = 61.5 cyklov**.
- 61.5 cyklov: interný vzorkovací kondenzátor ADC sa musí stihnúť nabiť cez výstupný odpor modulu mikrofónu; 1.5 cyklu nestačí.
- Čas prevodu: (61.5 + 12.5) / 64 MHz ≈ 1.2 µs ≪ 62.5 µs (perióda 16 kHz).

**Kód – aktivácia ADC** (`USER CODE BEGIN 2`, pred spustením TIM2). Postup podľa RM0316 (kapitola ADC: kalibrácia pri ADEN = 0 → ADEN a čakanie na ADRDY → ADSTART):
```c
LL_ADC_StartCalibration(ADC1, LL_ADC_SINGLE_ENDED);
while (LL_ADC_IsCalibrationOnGoing(ADC1));
LL_mDelay(1);
LL_ADC_Enable(ADC1);
while (!LL_ADC_IsActiveFlag_ADRDY(ADC1));
LL_ADC_REG_StartConversion(ADC1);   // pri externom triggri čaká na TRGO
```

**Overenie (dočasný test):** po príznaku **EOC** sa prečíta výsledok, každá 1600. vzorka sa pošle do terminálu (16 000 / 1600 = 10 hodnôt/s):
```c
if (LL_ADC_IsActiveFlag_EOC(ADC1))
{
    uint16_t v = LL_ADC_REG_ReadConversionData12(ADC1);
    if (++n >= 1600) { n = 0; sprintf(buf, "%u\r\n", v); usart2_send_string(buf); }
}
```
Hodnoty sa pohybujú okolo **~1500** (DC offset 1,25 V → 1,25 / 3,3 · 4095 ≈ 1551) a menia sa so zvukom; **Sample Rate: 10** potvrdzuje 16 kHz:

![ADC](docs/adc_values.png)

## Ďalšie kroky
- [x] TIM2 → 16 kHz trigger pre ADC
- [ ] ADC + DMA (circular, dvojitý buffer)
- [ ] odstránenie DC zložky, prevod na int16
- [ ] streamovanie do PC + Python skript na uloženie `.wav`
- [ ] nahrávanie 1 s po stlačení tlačidla (zber datasetu)