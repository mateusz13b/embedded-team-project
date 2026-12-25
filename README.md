# Audio acquisition – vetva `audio_branch`

Časť tímového projektu (rozpoznávanie hlasových povelov na STM32). Táto vetva zabezpečuje **snímanie zvuku z mikrofónu**, jeho prevod na 16 kHz / 16-bit PCM a posielanie do PC cez UART (zber datasetu).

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

## Ďalšie kroky
- [ ] TIM2 → 16 kHz trigger pre ADC
- [ ] ADC + DMA (circular, dvojitý buffer)
- [ ] odstránenie DC zložky, prevod na int16
- [ ] streamovanie do PC + Python skript na uloženie `.wav`
- [ ] nahrávanie 1 s po stlačení tlačidla (zber datasetu)