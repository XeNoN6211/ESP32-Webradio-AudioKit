# ESP32 Webradio – Gebruikershandleiding

## Inhoud
- [Overzicht](#overzicht)
- [Benodigdheden](#benodigdheden)
- [Installeren met Arduino IDE 2.3.11](#installeren-met-arduino-ide-2311)
- [SD-kaart voorbereiden](#sd-kaart-voorbereiden)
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
ESP32 Webradio speelt internetradio en lokaal opgeslagen mp3's af. Je bedient alles via een eenvoudige webinterface op **http://webradio.local** of op het IP-adres van de ESP32.
Deze build is getest met het **Ai-Thinker ESP32-Audio-Kit Serial to WI-FI Development Board** (ESP32-A1S met ES8388-codec).

![Ai-Thinker ESP32-Audio-Kit](img/Ai-Thinker-ESP32-Audio-Kit.png)

## Benodigdheden
- Ai-Thinker ESP32-Audio-Kit Serial to WI-FI Development Board (v2.2)
- MicroSD-kaart (zie [SD-kaart voorbereiden](#sd-kaart-voorbereiden))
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

## SD-kaart voorbereiden
Je hoeft alleen je zenderlijst op de SD-kaart te zetten. Pak `SD card files.zip` uit en zet `zender_data.csv` in de **root** van de SD-kaart (zie [voorbeeld](#voorbeeld-zender_datacsv)).

Wil je ook mp3's afspelen, maak dan mappen `/mp3_0`, `/mp3_1`, … aan en zet daar je mp3-bestanden in (alleen mp3's).

De radio maakt de overige bestanden zelf aan:

| Bestand / map | Wordt aangemaakt door |
|---|---|
| `/ssid`, `/pswd` | De [netwerkpagina](#netwerkinstellingen), als je daar je WiFi-gegevens invult |
| `/totaal`, `/songlijst0`, `/songlijst1`, … | [mp3 lijst maken](#mp3-lijst-maken) |

> Het bestand `/ip` uit oudere versies wordt niet meer gebruikt en mag weg: de radio krijgt zijn IP-adres automatisch van je router.

## Eerste start
1. Plaats de microSD-kaart in de ESP32 en zet hem aan.
2. **Nog geen WiFi ingesteld** (of verbinden lukt niet binnen 15 seconden)?
   De radio start dan als access point. Verbind je telefoon met WiFi-netwerk **`ESP32webradio`** (wachtwoord **`ESP32pswd`**) en open **http://192.168.4.1**. Vul op de [netwerkpagina](#netwerkinstellingen) je WiFi-naam en wachtwoord in en druk op **Bevestig**. De radio herstart na 5 seconden.
   _Liever zonder telefoon? Maak dan op de SD-kaart een bestand `/ssid` met je WiFi-naam en een bestand `/pswd` met je wachtwoord._
3. Is de radio met je WiFi verbonden, dan begint hij de laatst gekozen zender af te spelen.
4. Open in je browser **http://webradio.local** of `http://<IP-adres>`. Het IP-adres krijgt de radio automatisch van je router (DHCP); je ziet het onderaan de webpagina en in de seriële monitor (115200 baud).
   > Op sommige Android-toestellen werkt `webradio.local` niet; gebruik dan het IP-adres of zet in je router een DHCP-reservering.

## Webinterface
Op elke pagina zit rechtsboven de schakelaar **Donker** voor dark mode. Je keuze wordt per browser onthouden; heb je nog niets gekozen, dan volgt de pagina de licht/donker-instelling van je telefoon of computer.
Onderaan elke pagina staat het versienummer.

### Home
![Home](img/01-home.png)

- Bovenin zie je de huidige zender en (indien beschikbaar) de songtitel.
- **Stop / Play** stopt of hervat het afspelen.
- Met **- / +** blader je door je zenders. Na de laatste zender volgen **mp3 lijst maken** en **mp3 speler**. Druk op **OK** om je keuze te starten.
  Bevestig je niet binnen 5 seconden, dan springt de keuze terug naar wat er speelt.
- De gekozen zender wordt onthouden en na een herstart weer afgespeeld.
- Onderaan staan het IP-adres en het versienummer.

### EQ & Volume
![EQ & Volume](img/02-eq-volume.png)

- **L / M / H**: Equalizer laag/midden/hoog (-40 t/m +6 dB).
- **V**: Volume (0 t/m 21).
- Bevestig met **OK**. De instellingen worden opgeslagen en blijven bewaard na een herstart. Waarden buiten het bereik worden genegeerd.

### Zenders bewerken
![Zenders bewerken](img/03-edit-stations.png)

- Kies met **- / +** bij *Instellen zender en url* een plaats in de lijst (0 t/m 74, dus maximaal 75 zenders).
- Vul **zendernaam** (max. 39 tekens) en **url** in en druk op **OK**. Een komma in de naam wordt een spatie.
- Een plaats met een lege url (of een url die niet met `http` begint) wordt overgeslagen. Zo verwijder je een zender.
- De lijst wordt direct naar `zender_data.csv` op de SD-kaart geschreven.

### Netwerkinstellingen
![Netwerkinstellingen](img/04-network.png)

Deze pagina zie je alleen als de radio als access point draait (zie [Eerste start](#eerste-start)).

- Vul **ssid** (WiFi-naam) en **pswd** (wachtwoord) in en druk op **Bevestig**. Je krijgt een bevestiging en de radio herstart na 5 seconden. Het IP-adres wordt daarna automatisch door je router toegekend.
- Zonder WiFi is er geen internetradio, maar je kunt wel mp3's van de SD-kaart afspelen: kies met **- / + / OK** tussen **Stop mp3 speler**, **mp3 speler** en **Maak mp3 lijst**.
- **Stop / Play** en **EQ & Volume** werken hier hetzelfde als op de homepagina.

### MP3-lijst maken
![MP3-lijst maken](img/05-mp3-builder.png)

- Kies **mp3 lijst maken** (homepagina) of **Maak mp3 lijst** (netwerkpagina) en druk op **OK**.
- De radio leest de mappen `/mp3_0`, `/mp3_1`, … in en maakt songlijsten (`/songlijstX`) en `/totaal`. De voortgang zie je op de pagina; bij veel mp3's kan dit even duren.
- `/mp3_0` mag niet leeg zijn: het aantal bestanden daarin bepaalt hoe groot elke songlijst wordt.
- Na afloop start de **mp3 speler** vanzelf. Die speelt willekeurige nummers en gaat na elk nummer automatisch door.
- Staat er al een lijst op de kaart, dan verschijnt **EERST ALLE SONGLIJST MAPPEN EN /totaal VERWIJDEREN**. Verwijder die mappen en `/totaal` en probeer opnieuw.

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
  Controleer of elke URL in `zender_data.csv` met `http` begint _(het systeem filtert hierop)_ en of het bestand in de root van de SD-kaart staat.

- **Webinterface laadt niet**
  Probeer http://webradio.local, controleer het IP-adres in de seriële monitor of in je router, of verbind met het AP `ESP32webradio` en ga naar http://192.168.4.1.

- **Radio start steeds als access point**
  De WiFi-naam of het wachtwoord in `/ssid` / `/pswd` klopt niet, of je netwerk is niet binnen 15 seconden bereikbaar. Vul de gegevens opnieuw in op de netwerkpagina.

- **Geen geluid**
  Controleer de DIP-schakelaars (2 en 3 **ON**, 1, 4 en 5 **OFF**) en het volume (V groter dan 0). In de seriële monitor zie je meldingen van de audiobibliotheek.

- **MP3-speler start niet**
  Controleer of `/totaal` en `/songlijstX`-mappen zijn aangemaakt. Zo niet, laat opnieuw **mp3 lijst maken** lopen.
  Heb je de lijst gemaakt met een versie ouder dan **1.14**? Die lijst bevat geen mapnamen en werkt niet. Verwijder alle `/songlijstX`-mappen en `/totaal` van de SD-kaart en kies opnieuw **mp3 lijst maken**.

- **Welke versie draait er?**
  Het versienummer staat onderaan elke webpagina en in de seriële monitor bij het opstarten.

---
