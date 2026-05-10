# Měření SoC olověných baterií

## Zadání:

1. Popište zařízení pro monitorování kapacity olověné baterie (State of Charge - SoC).
2. Navrhněte HW a SW vybavení pro měření odebíraného proudu a napětí spolu s estimací zbývající kapacity baterie korigované průběžnými měřeními.
3. Realizujte zařízení spolu s webovým serverem pro vzdálený monitoring.
4. Demonstrujte funkčnost a proveďte větší sadu měření za účelem ověření a korekce estimačního algoritmu.

## Teorie

- monitorování nabíjecích a vybíjecích cyklů
  - měření zbývajícího napětí na baterii -> křivka V-SoC
  - různé nabíjecí cykly (často CC-CV nebo [vícekrokové](https://www.sciencedirect.com/topics/materials-science/battery-charging))
- baterie mohou ztratit až [50% kapacity po 60 (100% DoD) cyklech](https://www.researchgate.net/publication/322478132_Deep_Discharge_Behavior_of_Lead-Acid_Batteries_and_Modeling_of_Stationary_Battery_Energy_Storage_Systems)
- Peukertův efekt: s rostoucím vybíjecím proudem se snižuje dostupná kapacita
  - C_p = I^n \* t (C_p - dostupná kapacita, I - vybíjecí proud, n - peukertův exponent, t - čas)
  - Li baterie mají n ~1.05, olověné ~1.3

## Blokové schéma

Základní funkce a schopnosti celého měřícího systému jsou viditelné na blokovém schématu níže.

![Blokové schéma měřícího obvodu]()

## 3+1

| Kategorie     | Popis                                                                         |
| ------------- | ----------------------------------------------------------------------------- |
| 1. Vstupy     | napětí a proud na olověné baterii (typ 12V, max ~15A)                         |
| 2. Zpracování | -                                                                             |
| 3. Výstupy    | SoC baterie, časové průběhy vybíjecích cyklů, peukertův exponent              |
| 4. HW, SW     | olověná baterie (12V, 24V), ESP32 (MQTT), INA226 (I2C), programovatelná zátěž |

### 1. Vstupy

### 2. Zpracování dat

### 3. Výstupy

Stav baterie (SoC) aproximovaný firmwarem ESP32. Časové průběhy vybíjecích a nabíjecích cyklů. Aproximace peukertova exponentu.
Realtime monitoring měřených průběhů.

### 4. HW, SW

#### Dashboard

Dashboard realizuje vzdálený monitoring a management jednotlivých ESP zařízení a jde o jediný .html soubor, který přijímá telemetrii od MQTT brokera pomocí MQTT via WebSocket. V persistentní paměti ukládá informace o těchto zařízeních. Dashboard umožňuje odesílat textové příkazy libovolnému připojenému zařízení.

#### MQTT

MQTT slouží k realtime obousměrné komunikaci mezi ESP zařízením a dashboardem. Primárním účelem je získávání realtime měření z ESP, logování a ukládání těchto měření.
MQTT komunikace na síti je řízení tzv. MQTT brokerem (např. Mosquitto).

Implementován je následující příkazový protokol:

    led: ESP změní stav své on-board LED (primárně pro debug)

    ...

#### ESP32

Komunikuje pomocí sběrnice I2C se senzorem INA226.
Protokolem MQTT komunikuje s MQTT brokerem na stejné síti - odesílá měření a SoC baterie, přijímá příkazy a konfigurace snímače.

Pro umožnění realtime obousměrné komunikace je nutné aby se ESP32 subscribnulo ke konkrétnímu topicu, jako např. `devices/<device_name>/cmd`. Na tento topic publishuje data GUI/uživatel.

Primární úkoly:

- Vyčítání hodnot ze senzoru INA226
- Aproximace zbývající kapacity baterie
- Odesílání hodnot serveru
- Správa aktuálního stavu měření a měřící procedury

#### INA226

[GitHub](https://github.com/LaskaKit/INA226-Current-Sensor)

Senzor implementuje 0.1 ohm (možná 0.01, dokumentace nejasná) shunt-rezistor pro měření proudu. Kontaktem VBUS měří napětí na svorkách baterie. Z měřených dat vypočítává celkový výkon.

| Parametr  | Hodnota                                       |
| --------- | --------------------------------------------- |
| Napájení  | 2.7-5.5V (typ 330uA)                          |
| Rozsah    | VBUS až 36V                                   |
| ADC       | 16-bit, citlivost 1.25mV (VBUS) 2.5uV (shunt) |
| Max chyba | 0.1% gain error, 10uV offset                  |
| Teplota   | -40°C až 125°C                                |

#### Programovatelná zátěž

Pro docílení měření s různámi dobami trvání je navržena odporová zátěž podle obrázku níže.
Nejnižší využívaný R je 2,67ohm pomocí paralelního zapojení R1+R2 a R3. Hodnot mezi 8ohm a 220ohm je dosáhnuto paralelními kombinacemi 220ohm rezistorů (R4-7).
Schéma níže není úplně kompletní, jde spíš o obecné blokové schéma než konstrukční.

![Blokový diagram s MOSFETy](docs/block_diagram_mosfet.png)
