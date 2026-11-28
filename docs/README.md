# ESP32 Webradio – Gebruikershandleiding

## Inhoud
- [Overzicht](#overzicht)
- [Benodigdheden](#benodigdheden)
- [Installeren met Arduino IDE 2.3.11](#installeren-met-arduino-ide-2311)
- [Eerste start](#eerste-start)
- [Webinterface](#webinterface)
  - [Home](#home)
  - [EQ & Volume](#eq--volume)
  - [Zenders bewerken](#zenders-bewerken)
  - [Netwerkinstellingen](#netwerkinstellingen)
  - [MP3-lijst maken](#mp3-lijst-maken)
- [Voorbeeld `zender_data.csv`](#voorbeeld-zender_datacsv)
- [Veelvoorkomende problemen](#veelvoorkomende-problemen)

## Overzicht
ESP32 Webradio speelt internetradio en lokaal opgeslagen mp3's af. Je bedient alles via een eenvoudige webinterface op het IP-adres van de ESP32.  
Deze build is getest met **Ai-Thinker ESP32-Audio-Kit Serial to WI-FI Development Board**.

![Ai-Thinker ESP32-Audio-Kit](img/Ai-Thinker-ESP32-Audio-Kit.png)

## Benodigdheden
- Ai-Thinker ESP32-Audio-Kit Serial to WI-FI Development Board
- MicroSD-kaart (met `zender_data.csv` en optioneel mappen `mp3_0`, `mp3_1`, …)
- Voedingsadapter/Micro-USB
- WiFi-netwerk

## Installeren met Arduino IDE 2.3.11

**Board-pakket** (Tools → Board → Boards Manager): installeer **esp32 by Espressif Systems** versie **3.3.x** (getest met 3.3.13).

**Libraries:**

| Library | Versie | Installeren via |
|---|---|---|
| ESP Async WebServer (ESP32Async) | 3.12.x | Library Manager |
| Async TCP (ESP32Async) | 3.6.x | Library Manager |
| CSV Parser (michalmonday) | 1.4.x | Library Manager |
| ESP32-audioI2S (schreibfaul1) | 4.x | ZIP van [GitHub](https://github.com/schreibfaul1/ESP32-audioI2S) → Sketch → Include Library → Add .ZIP Library |
| es8388 (maditnerd) | – | ZIP van [GitHub](https://github.com/maditnerd/es8388) → Add .ZIP Library |

> Heb je nog de oude **me-no-dev** versies van ESPAsyncWebServer/AsyncTCP in je `Arduino/libraries` map staan? Verwijder die, anders kiest de IDE mogelijk de verkeerde.

**Board-instellingen (Tools):**
- Board: **ESP32 Wrover Module** (PSRAM staat hier altijd aan; ESP32-audioI2S werkt niet zonder PSRAM)
- Partition Scheme: **Huge APP (3MB No OTA/1MB SPIFFS)**

DIP-schakelaars op de Audio Kit v2.2: 2 en 3 **ON**, 1, 4 en 5 **OFF**.

## Eerste start
1. Plaats de microSD-kaart met `zender_data.csv` in de ESP32.
2. Start de ESP32 op.
3. Verbind met je router **of** met het AP `ESP32webradio` (wachtwoord: `ESP32pswd`).  
4. Open in je browser: **http://webradio.local** of `http://<IP-adres>` van de ESP32. Het IP-adres krijgt de radio automatisch van je router (DHCP); je ziet het onderaan de webpagina en in de seriële monitor.
   > Op sommige Android-toestellen werkt `webradio.local` niet; gebruik dan het IP-adres of zet in je router een DHCP-reservering.

## Webinterface

### Home
![Home](img/01-home.png)

- Bovenin zie je de huidige zender en (indien beschikbaar) de songtitel.
- Met **- / + / OK** kies je een zender uit je lijst.
- Rechtsboven zit de schakelaar **Donker** voor dark mode. Je keuze wordt per browser onthouden; heb je nog niets gekozen, dan volgt de pagina de licht/donker-instelling van je telefoon of computer.

### EQ & Volume
![EQ & Volume](img/02-eq-volume.png)

- **L / M / H**: Equalizerwaarden (-40 t/m +6 dB).
- **V**: Volume (0 t/m 21).
- Bevestig met **OK** om instellingen op te slaan.

### Zenders bewerken
![Zenders bewerken](img/03-edit-stations.png)

- Selecteer een **index** met **- / +** bij *Instellen zender en url*.
- Vul **zendernaam** en **url** in en druk op **OK**.
- De lijst wordt naar `zender_data.csv` teruggeschreven.

### Netwerkinstellingen
![Netwerkinstellingen](img/04-network.png)

- In **AP-modus** kun je **SSID** en **PSWD** instellen. Het IP-adres wordt automatisch door je router toegekend.
- Na bevestigen herstart de ESP32.

### MP3-lijst maken
![MP3-lijst maken](img/05-mp3-builder.png)

- Kies **mp3 lijst maken** in het selectieveld.
- Het systeem doorzoekt mappen `mp3_0`, `mp3_1`, … en maakt songlijsten (`/songlijstX`).
- Na afloop kun je via **mp3 speler** willekeurig afspelen.

## Voorbeeld `zender_data.csv`

> **Let op:** Dit bestand **heeft geen header**. Elke regel is:  
> `zendernaam,stream-url`.

Een klein voorbeeld (in de root van de SD-kaart als `/zender_data.csv`):

```
NPO Radio 1,http://icecast.omroep.nl/radio1-bb-mp3
Radio Joe Nederland,http://example.com/joe-nl-stream.mp3
Studio Brussel,http://icecast.vrtcdn.be/stubru-high.mp3
BBC Radio 6 Music,http://stream.live.vc.bbcmedia.co.uk/bbc_6music
KEXP,http://kexp-mp3-128.streamguys1.com/kexp128.mp3
```

> **Vervang** de URL van *Radio Joe Nederland* met de echte stream-URL die werkt voor jouw regio. Zorg dat de URL met `http` of `https` begint.

## Veelvoorkomende problemen

- **Geen zenders in de lijst zichtbaar**  
  Controleer of elke URL in `zender_data.csv` met `http` begint _(het systeem filtert hierop)_.

- **Webinterface laadt niet**  
  Probeer http://webradio.local, controleer het IP-adres in de seriële monitor of in je router, of verbind met het AP `ESP32webradio`.

- **MP3-speler start niet**  
  Controleer of `/totaal` en `/songlijstX`-bestanden/mappen zijn aangemaakt. Zo niet, laat opnieuw **mp3 lijst maken** lopen.
  Heb je de lijst gemaakt met een versie ouder dan **1.14**? Die lijst bevat geen mapnamen en werkt niet. Verwijder alle `/songlijstX`-mappen en `/totaal` van de SD-kaart en kies opnieuw **mp3 lijst maken**.

- **Welke versie draait er?**  
  Het versienummer staat onderaan beide webpagina's en in de seriële monitor bij het opstarten.

---
