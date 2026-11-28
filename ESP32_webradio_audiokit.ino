/*
* MIT License
*
* Permission is hereby granted, free of charge, to any person obtaining a copy
* of this software and associated documentation files (the "Software"), to deal
* in the Software without restriction, including without limitation the rights
* to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
* copies of the Software, and to permit persons to whom the Software is
* furnished to do so, subject to the following conditions:
*
* The above copyright notice and this permission notice shall be included in all
* copies or substantial portions of the Software.
*
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
* AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
* OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
* SOFTWARE.

ESP32_webradio_audiokit.ino
Versie: zie VERSIE hieronder (wordt ook onderaan de webpagina getoond)
Copyright (c) 2025 XeNoN62
Datum: 2026-11-28
Arduino IDE: 2.3.11
ESP32 core: esp32 by Espressif Systems 3.3.x (getest met 3.3.13)

ESP32 Webradio voor de Ai-Thinker ESP32 Audio Kit (ES8388).
Auteur: XeNoN62
Op basis van het originele project van thieu-b55; aangepast en opgeschoond.

Benodigdheden (libraries) - getest met deze versies:
  - ESP Async WebServer 3.12.x  (ESP32Async/ESPAsyncWebServer, via Library Manager)
  - Async TCP 3.6.x             (ESP32Async/AsyncTCP, via Library Manager)
    LET OP: de oude me-no-dev versies werken niet goed met core 3.x, verwijder die.
  - ESP32-audioI2S 4.x          (schreibfaul1/ESP32-audioI2S, ZIP install van GitHub)
  - es8388                      (maditnerd/es8388, ZIP install van GitHub)
  - CSV Parser 1.4.x            (michalmonday/CSV-Parser-for-Arduino, via Library Manager)
  - Preferences, SD, FS, SPI, Wire, ESPmDNS (onderdeel van ESP32 core)

Board settings:
  - Boards Manager: "esp32 by Espressif Systems" versie 3.3.x
  - Board: "ESP32 Wrover Module" (PSRAM staat hierbij altijd aan; ESP32-audioI2S vereist PSRAM)
  - Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)"
  - DIP schakelaars Audio Kit v2.2: 2 en 3 ON; 1, 4 en 5 OFF

SD kaart:
  - /zender_data.csv (zonder header, per regel: naam,url)
  - /ssid            (je WiFi naam)
  - /pswd            (je WiFi wachtwoord)
  - /mp3_0, /mp3_1   (mappen met mp3's) -> daarna "mp3 lijst maken" via de webpagina
  - /songlijstN, /totaal worden door "mp3 lijst maken" aangemaakt

Web UI (http://webradio.local of het IP adres uit de seriele monitor):
  - Zender kiezen, Play/Stop, EQ/Volume, zenderlijst bewerken, dark mode
  - Zonder WiFi start de radio als access point "ESP32webradio" (wachtwoord
    "ESP32pswd") met een pagina om ssid/wachtwoord in te stellen.

Versiegeschiedenis:
  1.17  Jaartal uit de voettekst van de webpagina's gehaald.
  1.16  Voettekst op alle pagina's (ook de bevestiging na opslaan WiFi):
        "ESP32 Webradio vX.XX - (c) 2025 XeNoN62 - MIT-licentie"
        ("All Rights Reserved" paste niet bij de MIT-licentie).
  1.15  Copyright- en versieregel gecentreerd op beide webpagina's.
  1.14  Code opgeschoond en gecontroleerd:
        - mp3 lijst bevatte alleen de bestandsnaam zonder map (file.name()
          geeft sinds core 2.x geen pad meer), waardoor de mp3 speler niets
          kon afspelen. Nu file.path(). Maak de mp3 lijst opnieuw aan
          (eerst alle /songlijstN mappen en /totaal van de SD verwijderen).
        - Het laatste mp3 nummer werd nooit gekozen (/totaal was 1 te laag).
        - Delen door nul als /mp3_0 leeg is of ontbreekt.
        - Zender -/+ knoppen lazen buiten de zenderlijst (urlarray[-1]).
        - Te lange zendernaam/url/ssid/wachtwoord kon geheugen overschrijven.
        - Meer dan 75 regels in zender_data.csv kon geheugen overschrijven.
        - SD kaart wordt niet meer vanuit de webserver beschreven (alleen
          vanuit loop()), zodat dat niet botst met het afspelen.
        - Zendernamen/titels met aanhalingstekens of < > breken de pagina niet meer.
        - Zonder ingestelde WiFi direct naar access point (geen 15 s wachten).
        - Ongebruikte variabelen en dubbele code verwijderd; HTML fouten
          (<labelfor>, iframe in head) hersteld.
        - Versienummer staat nu op een plek (VERSIE) en onderaan beide pagina's.
  1.13  Dynamisch IP adres (DHCP) i.p.v. vast IP; bereikbaar via
        http://webradio.local (mDNS); IP adres onderaan de webpagina.
  1.12  Dark mode schakelaar in de webinterface.
  1.11  Arduino IDE 2.3.11 / core 3.3.x / ESP32-audioI2S 4.x: audio callbacks
        omgezet naar Audio::audio_info_callback (songtitel, volgende mp3),
        MCLK via setPinout(), herstart niet meer vanuit de webserver,
        createDir() hing eeuwig, EQ controle op netwerkpagina hersteld.
  1.10  Play/Stop knoppen, send_P() vervangen door send().

Veel luisterplezier!
*/

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <SPI.h>
#include <Wire.h>
#include <FS.h>
#include <SD.h>
#include <Preferences.h>
#include <CSV_Parser.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "Audio.h"
#include "ES8388.h"

#define VERSIE              "1.17"

/* --------------------- Pinnen (ESP32-A1S Audio Kit v2.2, ES8388) --------------------- */
#define SD_CS               13
#define SPI_MOSI            15
#define SPI_MISO             2
#define SPI_SCK             14

#define I2S_BCLK            27
#define I2S_LRC             25
#define I2S_DOUT            26    // data van ESP32 naar de ES8388 (DSIN van de codec)
#define I2S_MCLK             0

#define IIC_CLK             32
#define IIC_DATA            33

#define PA_EN               21    // versterker aan/uit

/* --------------------- Instellingen --------------------- */
#define MAX_AANTAL_KANALEN  75
#define ZENDERNAAM_LENGTE   40
#define URL_LENGTE         196

#define KEUZE_MP3_LIJST     -2    // menu-item "mp3 lijst maken"
#define KEUZE_MP3_SPELER    -1    // menu-item "mp3 speler"

const char* AP_SSID   = "ESP32webradio";
const char* AP_PSWD   = "ESP32pswd";
const char* MDNS_NAAM = "webradio";      // bereikbaar als http://webradio.local

/* --------------------- Objecten --------------------- */
ES8388 dac;
Audio audio;
Preferences pref;
AsyncWebServer server(80);

/* --------------------- Zenders --------------------- */
char zenderarray[MAX_AANTAL_KANALEN][ZENDERNAAM_LENGTE];
char urlarray[MAX_AANTAL_KANALEN][URL_LENGTE];

/* --------------------- Status --------------------- */
// Deze variabelen worden zowel door de webserver (andere taak) als door
// loop() gebruikt. Zware acties (SD, audio) gebeuren alleen in loop().
volatile int gekozen = 1;            // zender/modus die nu speelt
volatile int keuze = 1;              // zender/modus die op de pagina geselecteerd is
volatile int array_index = MAX_AANTAL_KANALEN - 1;   // zender die bewerkt wordt
volatile int gn_keuze = 0;           // keuze op de netwerkpagina: 0 stop, 1 mp3 speler, 2 lijst maken
volatile bool kiezen = false;        // gebruiker is aan het kiezen (nog niet bevestigd)
volatile unsigned long wachttijd = 0;

volatile bool speel_mp3 = false;     // acties voor loop()
volatile bool webradio = false;
volatile bool schrijf_csv = false;
volatile bool lijst_maken = false;
volatile bool volgend_mp3 = false;
volatile bool netwerk_opslaan = false;

bool netwerk = false;                // verbonden met WiFi
bool mp3_modus = false;              // mp3 speler actief
bool songlijsten = false;            // songlijst bestond al bij "mp3 lijst maken"
unsigned long herstart_tijd = 0;
bool herstarten = false;

int volume_gekozen, laag_gekozen, midden_gekozen, hoog_gekozen;
int volume_keuze, laag_keuze, midden_keuze, hoog_keuze;

int mp3_per_songlijst = 0;           // aantal bestanden in /mp3_0 (= bestanden per songlijst)
int mp3_aantal = 0;                  // teller tijdens het maken van de lijst
int totaalmp3 = 0;
unsigned long inlezen_begin = 0;
String mp3_folder;                   // map die nu ingelezen wordt
String mp3titel;
String streamsong;

char ssid[40];
char password[64];
String nieuw_ssid;                   // door webserver ingevuld, door loop() opgeslagen
String nieuw_pswd;

/* --------------------- Hulpfuncties --------------------- */
// Lees een heel bestand als tekst. Geeft "" als het bestand niet bestaat.
String leesBestand(fs::FS &fs, const char* path){
  File file = fs.open(path);
  if(!file){
    Serial.printf("Kan bestand niet openen om te lezen: %s\n", path);
    return String();
  }
  String inhoud = file.readString();
  file.close();
  return inhoud;
}

void schrijfBestand(fs::FS &fs, const char* path, const char* tekst){
  File file = fs.open(path, FILE_WRITE);
  if(!file){
    Serial.printf("Kan bestand niet openen om te schrijven: %s\n", path);
    return;
  }
  file.print(tekst);
  file.close();
}

// Verwijder regeleinden (\r \n) aan het eind, spaties blijven staan
String zonderRegeleinde(String s){
  while(s.length() && (s.endsWith("\n") || s.endsWith("\r"))){
    s.remove(s.length() - 1);
  }
  return s;
}

// Tekst veilig in een HTML pagina of value="..." zetten
String htmlVeilig(const String& s){
  String uit;
  uit.reserve(s.length() + 8);
  for(unsigned int i = 0; i < s.length(); i++){
    char c = s[i];
    switch(c){
      case '&': uit += "&amp;";  break;
      case '<': uit += "&lt;";   break;
      case '>': uit += "&gt;";   break;
      case '"': uit += "&quot;"; break;
      case '\'': uit += "&#39;"; break;
      default:  uit += c;        break;
    }
  }
  return uit;
}

bool isGeldigeZender(int i){
  return (i >= 0) && (i < MAX_AANTAL_KANALEN) && (urlarray[i][0] == 'h');
}

// Volgende/vorige keuze in de rij: alle geldige zenders, "mp3 lijst maken", "mp3 speler"
int volgendeKeuze(int huidig, int richting){
  int lijst[MAX_AANTAL_KANALEN + 2];
  int n = 0;
  for(int i = 0; i < MAX_AANTAL_KANALEN; i++){
    if(isGeldigeZender(i)){
      lijst[n++] = i;
    }
  }
  lijst[n++] = KEUZE_MP3_LIJST;
  lijst[n++] = KEUZE_MP3_SPELER;
  int pos = -1;
  for(int i = 0; i < n; i++){
    if(lijst[i] == huidig){
      pos = i;
      break;
    }
  }
  if(pos < 0){
    pos = (richting > 0) ? n - 1 : 0;   // onbekend: begin aan het begin/eind
  }
  pos = (pos + richting + n) % n;
  return lijst[pos];
}

/* --------------------- Audio callback --------------------- */
// ESP32-audioI2S 4.x: alle meldingen komen binnen via deze ene callback
void my_audio_info(Audio::msg_t m){
  switch(m.e){
    case Audio::evt_streamtitle:
      if(!kiezen && m.msg){
        streamsong = m.msg;
      }
      break;
    case Audio::evt_eof:
      if(mp3_modus){                 // alleen bij mp3 van SD naar het volgende nummer
        volgend_mp3 = true;
      }
      break;
    case Audio::evt_info:
    case Audio::evt_log:
      if(m.msg){
        Serial.printf("audio: %s\n", m.msg);
      }
      break;
    default:
      break;
  }
}

/* --------------------- MP3 lijst maken --------------------- */
// Opbouw op de SD kaart:
//   /songlijstN/sX  bevat het volledige pad van mp3 nummer X
//   /totaal         bevat het aantal mp3's
// Elke songlijst map bevat evenveel bestanden als er in /mp3_0 staan.

int telBestanden(fs::FS &fs, const char* map){
  File root = fs.open(map);
  if(!root || !root.isDirectory()){
    return 0;
  }
  int aantal = 0;
  File file = root.openNextFile();
  while(file){
    if(!file.isDirectory()){
      aantal++;
    }
    file = root.openNextFile();
  }
  return aantal;
}

// Zet alle mp3's uit een map in de songlijsten. Geeft false als de map niet bestaat.
bool maakLijstVanMap(fs::FS &fs, const char* map, int &songlijst_vorig){
  File root = fs.open(map);
  if(!root || !root.isDirectory()){
    return false;
  }
  File file = root.openNextFile();
  while(file){
    if(!file.isDirectory()){
      int songlijst_index = mp3_aantal / mp3_per_songlijst;
      if(songlijst_index != songlijst_vorig){
        songlijst_vorig = songlijst_index;
        String lijstmap = "/songlijst" + String(songlijst_index);
        if(fs.exists(lijstmap)){
          songlijsten = true;          // oude lijst nog aanwezig: stoppen
          return false;
        }
        fs.mkdir(lijstmap);
      }
      String bestand = "/songlijst" + String(songlijst_index) + "/s" + String(mp3_aantal);
      schrijfBestand(fs, bestand.c_str(), file.path());
      mp3_aantal++;
    }
    file = root.openNextFile();
  }
  return true;
}

void mp3_lijst_maken_gekozen(){
  inlezen_begin = millis();
  mp3_aantal = 0;
  songlijsten = false;

  mp3_per_songlijst = telBestanden(SD, "/mp3_0");
  Serial.printf("bestanden in /mp3_0: %d\n", mp3_per_songlijst);
  if(mp3_per_songlijst <= 0){
    Serial.println("geen mp3's in /mp3_0, lijst niet gemaakt");
    lijst_maken = false;
    return;
  }
  pref.putShort("files", mp3_per_songlijst);

  int songlijst_vorig = -1;
  for(int teller = 0; ; teller++){
    mp3_folder = "/mp3_" + String(teller);
    Serial.printf("inlezen %s (%d mp3's, %lu s)\n", mp3_folder.c_str(), mp3_aantal, (millis() - inlezen_begin) / 1000);
    if(!maakLijstVanMap(SD, mp3_folder.c_str(), songlijst_vorig)){
      break;
    }
  }
  lijst_maken = false;
  if(songlijsten){
    Serial.println("songlijst bestaat al, eerst alle /songlijstN mappen verwijderen");
    return;
  }
  schrijfBestand(SD, "/totaal", String(mp3_aantal).c_str());
  Serial.printf("mp3 lijst klaar: %d nummers in %lu s\n", mp3_aantal, (millis() - inlezen_begin) / 1000);
  keuze = KEUZE_MP3_SPELER;
  gekozen = KEUZE_MP3_SPELER;
  mp3_gekozen();
}

/* --------------------- MP3 speler --------------------- */
void mp3_volgend(){
  if((totaalmp3 <= 0) || (mp3_per_songlijst <= 0)){
    Serial.println("geen mp3 lijst, eerst 'mp3 lijst maken' gebruiken");
    return;
  }
  for(int poging = 0; poging < 20; poging++){
    int volgend = random(totaalmp3);
    String songfile = "/songlijst" + String(volgend / mp3_per_songlijst) + "/s" + String(volgend);
    String pad = zonderRegeleinde(leesBestand(SD, songfile.c_str()));
    if(!pad.startsWith("/")){
      Serial.println("oude mp3 lijst (zonder map): verwijder /songlijstN en /totaal en maak de lijst opnieuw");
      return;
    }
    if(audio.connecttoFS(SD, pad.c_str())){
      mp3titel = pad.substring(pad.lastIndexOf('/') + 1);
      if(mp3titel.endsWith(".mp3") || mp3titel.endsWith(".MP3")){
        mp3titel.remove(mp3titel.length() - 4);
      }
      streamsong = mp3titel;
      return;
    }
  }
  Serial.println("geen afspeelbare mp3 gevonden");
}

void mp3_gekozen(){
  mp3_modus = true;
  totaalmp3 = zonderRegeleinde(leesBestand(SD, "/totaal")).toInt();
  mp3_volgend();
}

/* --------------------- Radio --------------------- */
void radio_gekozen(){
  mp3_modus = false;
  kiezen = false;
  if(!isGeldigeZender(gekozen)){
    gekozen = volgendeKeuze(-1, 1);    // eerste geldige zender
    keuze = gekozen;
    if(!isGeldigeZender(gekozen)){
      Serial.println("geen zenders in zender_data.csv");
      return;
    }
  }
  audio.stopSong();
  delay(100);
  audio.connecttohost(urlarray[gekozen]);
}

/* --------------------- Zenderlijst (CSV) --------------------- */
void lees_CSV(){
  CSV_Parser cp("ss", false, ',');
  if(!cp.readSDfile("/zender_data.csv")){
    Serial.println("kan /zender_data.csv niet lezen");
    return;
  }
  char **station_naam = (char**)cp[0];
  char **station_url = (char**)cp[1];
  int rijen = min(cp.getRowsCount(), MAX_AANTAL_KANALEN);
  for(int i = 0; i < rijen; i++){
    strlcpy(zenderarray[i], station_naam[i], sizeof(zenderarray[i]));
    strlcpy(urlarray[i], station_url[i], sizeof(urlarray[i]));
  }
}

void schrijf_naar_csv(){
  File file = SD.open("/zender_data.csv", FILE_WRITE);   // FILE_WRITE maakt het bestand leeg
  if(!file){
    Serial.println("kan /zender_data.csv niet schrijven");
    return;
  }
  for(int i = 0; i < MAX_AANTAL_KANALEN; i++){
    file.printf("%s,%s\n", zenderarray[i], urlarray[i]);
  }
  file.close();
  lees_CSV();
}

/* --------------------- HTML --------------------- */
// Gedeelde stijl en script voor de dark mode schakelaar.
// Let op: geen procentteken gebruiken in de HTML pagina's, dat is het
// placeholder-teken van de template processor.
const char thema_css[] = R"rawliteral(
.thema-ruimte{height:22px;}
.thema{position:absolute;top:8px;right:10px;font-family:sans-serif;font-size:12px;display:flex;align-items:center;gap:6px;cursor:pointer;user-select:none;}
.thema input{display:none;}
.schuif{width:36px;height:20px;background:#bbb;border-radius:10px;position:relative;}
.schuif:after{content:"";position:absolute;top:2px;left:2px;width:16px;height:16px;border-radius:8px;background:#fff;}
html.klaar .schuif{transition:background .2s;}
html.klaar .schuif:after{transition:left .2s;}
.thema input:checked + .schuif{background:#4a90e2;}
.thema input:checked + .schuif:after{left:18px;}
html.donker{color-scheme:dark;}
html.donker body{background:#121212;color:#e6e6e6;}
html.donker input[type=text]{background:#1e1e1e;color:#e6e6e6;border:1px solid #555;}
html.donker input[type=submit]{background:#2c2c2c;color:#e6e6e6;border:1px solid #555;border-radius:4px;}
html.donker input[type=submit]:active{background:#3a3a3a;}
)rawliteral";

const char thema_js[] = R"rawliteral(
(function(){
  var t = null;
  try { t = localStorage.getItem('thema'); } catch(e) {}
  var donker = (t === 'donker') || (t === null && window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches);
  if (donker) { document.documentElement.classList.add('donker'); }
  document.addEventListener('DOMContentLoaded', function(){
    var s = document.getElementById('themaSchakelaar');
    if (!s) { return; }
    s.checked = document.documentElement.classList.contains('donker');
    setTimeout(function(){ document.documentElement.classList.add('klaar'); }, 50);
    s.addEventListener('change', function(){
      document.documentElement.classList.toggle('donker', s.checked);
      try { localStorage.setItem('thema', s.checked ? 'donker' : 'licht'); } catch(e) {}
    });
  });
})();
)rawliteral";

const char index_html[] = R"rawliteral(
<!DOCTYPE HTML>
<html>
  <head>
    <meta charset="utf-8">
    <title>Internetradio bediening</title>
    <meta name="viewport" content="width=device-width, initial-scale=.85">
    <link rel="stylesheet" href="/thema.css">
    <script src="/thema.js"></script>
  </head>
  <body>
    <iframe style="display:none" name="hidden-form"></iframe>
    <label class="thema"><span>Donker</span><input type="checkbox" id="themaSchakelaar"><span class="schuif"></span></label>
    <div class="thema-ruimte"></div>
    <h3><center> ESP32 internetradio webinterface </center></h3>
    <h5><center> %zenderNu% </center></h5>
    <p><small><center>%song%</center></small></p>

    <!-- Play / Stop -->
    <form action="/get" target="hidden-form">
      <center>
        <input type="submit" name="stop" value="Stop" onclick="bevestig()">
        &nbsp;&nbsp;&nbsp;
        <input type="submit" name="play" value="Play" onclick="bevestig()">
      </center>
    </form>
    <br>

    <center>
      <input type="text" style="text-align:center;" value="%selecteren%" name="keuze" size=30>
    </center>
      <br>
    <form action="/get" target="hidden-form">
    <center>
      <input type="submit" name="minKeuze" value="   -   " onclick="bevestig()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="plusKeuze" value="   +   " onclick="bevestig()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="bevestigKeuze" value="OK" onclick="bevestig()">
    </center>
    </form>
    <br>
    <p><small><b><center>%tekst1%</center></b></small></p>
    <p><small><center>%tekst2%</center></small></p>
    <p><small><b><center>%tekst3%</center></b></small></p>
    <p><small><center>%tekst4%</center></small></p>
    <p><small><b><center>%tekst5%</center></b></small></p>
    <p><small><center>%tekst6%</center></small></p>
    <p><small><center><b>EQ -40 <-> 6 &nbsp;&nbsp;&nbsp;&nbsp;&nbsp; Volume 0 <->21</b></center></small></p>
    <form action="/get" target="hidden-form">
    <small>
    <center>
      <label>L :</label>
      <input type="text" style="text-align:center;" value="%laag_kiezen%"   name="laag_keuze"   size=1>
      &nbsp;&nbsp;
      <label>M :</label>
      <input type="text" style="text-align:center;" value="%midden_kiezen%" name="midden_keuze" size=1>
      &nbsp;&nbsp;
      <label>H :</label>
      <input type="text" style="text-align:center;" value="%hoog_kiezen%"   name="hoog_keuze"   size=1>
      &nbsp;&nbsp;
      <label>V :</label>
      <input type="text" style="text-align:center;" value="%volume_kiezen%" name="volume_keuze" size=1>
    </center>
    </small>
    <br>
    <center>
      <input type="submit" name="bevestig_volume" value="OK" onclick="bevestig()">
    </center>
    </form>
    <br>
    <h5><center> Instellen zender en url : %array_index% </center></h5>
    <form action="/get" target="hidden-form">
    <center>
    <input type="text" style="text-align:center;" value="%zender%" name="zender" size=30>
    </center>
     <br>
    <center>
    <input type="text" style="text-align:center;" value="%url%" name="url" size=40>
    </center>
    <br>
    <center>
      <input type="submit" name="array_index_min" value="   -   " onclick="bevestig()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="array_index_plus" value="   +   " onclick="bevestig()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="bevestig_zender" value="OK" onclick="bevestig()">
    </center>
    </form>
    <br>
    <br>
    <p><small><center>IP: %ip_adres% &nbsp;&middot;&nbsp; http://webradio.local</center></small></p>
    <h6 style="text-align:center;">ESP32 Webradio v%versie% &middot; &copy; XeNoN62 &middot; MIT-licentie</h6>
    <script>
      function bevestig(){
        setTimeout(function(){document.location.reload();},250);
      }
    </script>
  </body>
</html>
)rawliteral";

const char netwerk_html[] = R"rawliteral(
<!DOCTYPE HTML>
<html>
  <head>
    <meta charset="utf-8">
    <title>Netwerk instellingen</title>
    <meta name="viewport" content="width=device-width, initial-scale=.85">
    <link rel="stylesheet" href="/thema.css">
    <script src="/thema.js"></script>
    <style>
        div.kader { position: relative; width: 400px; height: 12px; }
        div.links{ position: absolute; left : 0px; width: auto; height: 12px; }
        div.links_midden{ position:absolute; left:  80px; width: auto; height: 12px; }
        div.blanco_20{ width: auto; height: 20px; }
        div.blanco_40{ width: auto; height: 40px; }
    </style>
  </head>
  <body>
    <iframe style="display:none" name="hidden-form"></iframe>
    <label class="thema"><span>Donker</span><input type="checkbox" id="themaSchakelaar"><span class="schuif"></span></label>
    <div class="thema-ruimte"></div>
    <p><small><center>%song%</center></small></p>

    <!-- Play / Stop -->
    <form action="/get" target="hidden-form">
      <center>
        <input type="submit" name="stop" value="Stop" onclick="ok()">
        &nbsp;&nbsp;&nbsp;
        <input type="submit" name="play" value="Play" onclick="ok()">
      </center>
    </form>
    <br>

    <center>
      <input type="text" style="text-align:center;" value="%selectie%" name="keuze" size=30>
    </center>
      <br>
    <form action="/get" target="hidden-form">
    <center>
      <input type="submit" name="min" value="   -   " onclick="ok()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="plus" value="   +   " onclick="ok()">
      &nbsp;&nbsp;&nbsp;
      <input type="submit" name="bevestig_mp3" value="OK" onclick="ok()">
    </center>
    </form>
    <br>
    <p><small><b><center>%tekst1%</center></b></small></p>
    <p><small><center>%tekst2%</center></small></p>
    <p><small><b><center>%tekst3%</center></b></small></p>
    <p><small><center>%tekst4%</center></small></p>
    <p><small><b><center>%tekst5%</center></b></small></p>
    <p><small><center>%tekst6%</center></small></p>
    <p><small><center><b>EQ -40 <-> 6 &nbsp;&nbsp;&nbsp;&nbsp;&nbsp; Volume 0 <->21</b></center></small></p>
    <form action="/get" target="hidden-form">
    <small>
    <center>
      <label>L :</label>
      <input type="text" style="text-align:center;" value="%laag_kiezen%"   name="laag_keuze"   size=1>
      &nbsp;&nbsp;
      <label>M :</label>
      <input type="text" style="text-align:center;" value="%midden_kiezen%" name="midden_keuze" size=1>
      &nbsp;&nbsp;
      <label>H :</label>
      <input type="text" style="text-align:center;" value="%hoog_kiezen%"   name="hoog_keuze"   size=1>
      &nbsp;&nbsp;
      <label>V :</label>
      <input type="text" style="text-align:center;" value="%volume_kiezen%" name="volume_keuze" size=1>
    </center>
    </small>
    <br>
    <center>
      <input type="submit" name="bevestig_volume" value="OK" onclick="ok()">
    </center>
    </form>
    <br><br>
    <h5><center><strong>ESP32 Netwerk instellingen</strong></center></h5>
    <form action="/get">
    <small>
    <div class="kader">
      <div class="links"><b>ssid :</b></div>
      <div class="links_midden"><input type="text" style="text-align:center;" name="ssid"></div>
    </div>
    <div class="blanco_40">&nbsp;</div>
    <div class="kader">
      <div class="links"><b>pswd :</b></div>
      <div class="links_midden"><input type="text" style="text-align:center;" name="pswd"></div>
    </div>
    <div class="blanco_20">&nbsp;</div>
    </small>
    <center><input type="submit" value="Bevestig"></center>
    </form>
    <br>
    <h6 style="text-align:center;">ESP32 Webradio v%versie% &middot; &copy; XeNoN62 &middot; MIT-licentie</h6>
    <script>
      function ok(){
        setTimeout(function(){document.location.reload();},250);
      }
    </script>
  </body>
</html>
)rawliteral";

/* --------------------- Template processor --------------------- */
String naamVanKeuze(int k){
  if(k == KEUZE_MP3_LIJST)  return "mp3 lijst maken";
  if(k == KEUZE_MP3_SPELER) return "mp3 speler";
  if((k >= 0) && (k < MAX_AANTAL_KANALEN)) return htmlVeilig(zenderarray[k]);
  return String();
}

String processor(const String& var){
  bool bezig = lijst_maken;
  if(var == "versie")        return VERSIE;
  if(var == "zenderNu")      return naamVanKeuze(gekozen);
  if(var == "song")          return htmlVeilig(streamsong);
  if(var == "selecteren"){
    if(gn_keuze == 1) return naamVanKeuze(KEUZE_MP3_SPELER);
    return naamVanKeuze(keuze);
  }
  if(var == "selectie"){
    if(gn_keuze == 1) return "mp3 speler";
    if(gn_keuze == 2) return "Maak mp3 lijst";
    return "Stop mp3 speler";
  }
  if(var == "tekst1"){
    if(bezig)       return "inlezen van : ";
    if(songlijsten) return "EERST ALLE SONGLIJST MAPPEN EN /totaal VERWIJDEREN";
    return String();
  }
  if(var == "tekst2")        return bezig ? htmlVeilig(mp3_folder) : String();
  if(var == "tekst3")        return bezig ? String("aantal mp3's ingelezen : ") : String();
  if(var == "tekst4")        return bezig ? String(mp3_aantal) : String();
  if(var == "tekst5")        return bezig ? String("seconden reeds bezig : ") : String();
  if(var == "tekst6")        return bezig ? String((millis() - inlezen_begin) / 1000) : String();
  if(var == "laag_kiezen")   return String(laag_gekozen);
  if(var == "midden_kiezen") return String(midden_gekozen);
  if(var == "hoog_kiezen")   return String(hoog_gekozen);
  if(var == "volume_kiezen") return String(volume_gekozen);
  if(var == "array_index")   return String(array_index);
  if(var == "zender")        return htmlVeilig(zenderarray[array_index]);
  if(var == "url")           return htmlVeilig(urlarray[array_index]);
  if(var == "ip_adres")      return WiFi.localIP().toString();
  return String();
}

/* --------------------- Webserver --------------------- */
volatile bool eq_toepassen = false;
volatile bool stoppen = false;

// Play / Stop knoppen (beide pagina's)
void verwerkPlayStop(AsyncWebServerRequest *request){
  if(request->hasParam("stop")){
    kiezen = false;
    stoppen = true;
  }
  if(request->hasParam("play")){
    kiezen = false;
    if((gekozen == KEUZE_MP3_SPELER) || (keuze == KEUZE_MP3_SPELER) || (gn_keuze == 1)){
      speel_mp3 = true;
    }
    else{
      webradio = true;
    }
  }
}

// EQ en volume (beide pagina's); toepassen gebeurt in loop()
void verwerkEQ(AsyncWebServerRequest *request){
  if(request->hasParam("laag_keuze"))   laag_keuze   = request->getParam("laag_keuze")->value().toInt();
  if(request->hasParam("midden_keuze")) midden_keuze = request->getParam("midden_keuze")->value().toInt();
  if(request->hasParam("hoog_keuze"))   hoog_keuze   = request->getParam("hoog_keuze")->value().toInt();
  if(request->hasParam("volume_keuze")) volume_keuze = request->getParam("volume_keuze")->value().toInt();
  if(request->hasParam("bevestig_volume")){
    eq_toepassen = true;
  }
}

// Formulieren op de radiopagina (met WiFi)
void verwerkRadioPagina(AsyncWebServerRequest *request){
  wachttijd = millis();
  kiezen = true;
  verwerkPlayStop(request);
  verwerkEQ(request);

  if(request->hasParam("minKeuze")){
    keuze = volgendeKeuze(keuze, -1);
  }
  if(request->hasParam("plusKeuze")){
    keuze = volgendeKeuze(keuze, 1);
  }
  if(request->hasParam("bevestigKeuze") && kiezen){
    kiezen = false;
    if(keuze == KEUZE_MP3_LIJST){
      lijst_maken = true;
    }
    else if(keuze == KEUZE_MP3_SPELER){
      gekozen = keuze;
      speel_mp3 = true;
    }
    else{
      webradio = true;
    }
  }

  // zenderlijst bewerken
  if(request->hasParam("array_index_min")){
    array_index = (array_index <= 0) ? MAX_AANTAL_KANALEN - 1 : array_index - 1;
  }
  if(request->hasParam("array_index_plus")){
    array_index = (array_index >= MAX_AANTAL_KANALEN - 1) ? 0 : array_index + 1;
  }
  if(request->hasParam("bevestig_zender")){
    String naam = request->hasParam("zender") ? request->getParam("zender")->value() : String();
    String adres = request->hasParam("url") ? request->getParam("url")->value() : String();
    naam.replace(",", " ");             // komma is het scheidingsteken in de CSV
    naam.trim();
    adres.trim();
    strlcpy(zenderarray[array_index], naam.c_str(), sizeof(zenderarray[array_index]));
    strlcpy(urlarray[array_index], adres.c_str(), sizeof(urlarray[array_index]));
    schrijf_csv = true;
  }
}

// Formulieren op de netwerkpagina (access point, zonder WiFi)
void verwerkNetwerkPagina(AsyncWebServerRequest *request){
  wachttijd = millis();
  kiezen = true;
  verwerkPlayStop(request);
  verwerkEQ(request);

  if(request->hasParam("min")){
    gn_keuze = (gn_keuze <= 0) ? 2 : gn_keuze - 1;
  }
  if(request->hasParam("plus")){
    gn_keuze = (gn_keuze >= 2) ? 0 : gn_keuze + 1;
  }
  if(request->hasParam("bevestig_mp3")){
    kiezen = false;
    if(gn_keuze == 0){
      stoppen = true;
    }
    if(gn_keuze == 1){
      speel_mp3 = true;
    }
    if(gn_keuze == 2){
      lijst_maken = true;
    }
  }
  if(request->hasParam("ssid") && request->hasParam("pswd")){
    String s = request->getParam("ssid")->value();
    if(s.length() > 0){
      nieuw_ssid = s;
      nieuw_pswd = request->getParam("pswd")->value();
      netwerk_opslaan = true;          // opslaan en herstarten in loop()
    }
  }
}

void html_input(){
  // dark mode bestanden (voor beide pagina's)
  server.on("/thema.css", HTTP_GET, [](AsyncWebServerRequest *request){
    AsyncWebServerResponse *response = request->beginResponse(200, "text/css", thema_css);
    response->addHeader("Cache-Control", "max-age=86400");
    request->send(response);
  });
  server.on("/thema.js", HTTP_GET, [](AsyncWebServerRequest *request){
    AsyncWebServerResponse *response = request->beginResponse(200, "application/javascript", thema_js);
    response->addHeader("Cache-Control", "max-age=86400");
    request->send(response);
  });
  if(netwerk){
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
      request->send(200, "text/html", index_html, processor);
    });
    server.on("/get", HTTP_GET, [](AsyncWebServerRequest *request){
      verwerkRadioPagina(request);
      request->send(200, "text/plain", "OK");
    });
  }
  else{
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
      request->send(200, "text/html", netwerk_html, processor);
    });
    server.on("/get", HTTP_GET, [](AsyncWebServerRequest *request){
      verwerkNetwerkPagina(request);
      if(request->hasParam("ssid")){
        request->send(200, "text/html",
          "<!DOCTYPE HTML><html><head><meta charset=\"utf-8\">"
          "<meta name=\"viewport\" content=\"width=device-width\"></head>"
          "<body style=\"font-family:sans-serif;text-align:center;padding-top:40px\">"
          "<h3>WiFi gegevens opgeslagen</h3>"
          "<p>De radio herstart over 5 seconden en maakt verbinding met je netwerk.</p>"
          "<p>Daarna bereikbaar via <b>http://webradio.local</b> of het IP adres uit je router.</p>"
          "<br><h6>ESP32 Webradio v" VERSIE " &middot; &copy; XeNoN62 &middot; MIT-licentie</h6>"
          "</body></html>");
      }
      else{
        request->send(200, "text/plain", "OK");
      }
    });
  }
  server.begin();
}

/* --------------------- Setup --------------------- */
void leesInstellingen(){
  pref.begin("WebRadio", false);
  if(pref.getString("controle") != "dummy geladen"){
    pref.putShort("station", 1);
    pref.putShort("volume", 10);
    pref.putShort("laag", 0);
    pref.putShort("midden", 0);
    pref.putShort("hoog", 0);
    pref.putShort("files", 0);
    pref.putString("controle", "dummy geladen");
  }
  gekozen           = pref.getShort("station");
  volume_gekozen    = volume_keuze = pref.getShort("volume");
  laag_gekozen      = laag_keuze   = pref.getShort("laag");
  midden_gekozen    = midden_keuze = pref.getShort("midden");
  hoog_gekozen      = hoog_keuze   = pref.getShort("hoog");
  mp3_per_songlijst = pref.getShort("files");
}

bool verbindWiFi(){
  strlcpy(ssid, zonderRegeleinde(leesBestand(SD, "/ssid")).c_str(), sizeof(ssid));
  strlcpy(password, zonderRegeleinde(leesBestand(SD, "/pswd")).c_str(), sizeof(password));
  if(ssid[0] == 0){
    Serial.println("geen WiFi ingesteld (/ssid ontbreekt of is leeg)");
    return false;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_NAAM);
  WiFi.begin(ssid, password);         // dynamisch IP adres (DHCP)
  unsigned long start = millis();
  while(WiFi.status() != WL_CONNECTED){
    if(millis() - start > 15000){
      Serial.println("WiFi verbinding mislukt");
      return false;
    }
    delay(500);
  }
  Serial.printf("Verbonden, IP adres: %s\n", WiFi.localIP().toString().c_str());
  if(MDNS.begin(MDNS_NAAM)){
    MDNS.addService("http", "tcp", 80);
    Serial.println("Ook bereikbaar via http://webradio.local");
  }
  return true;
}

void setup(){
  Serial.begin(115200);
  Serial.printf("\nESP32 webradio versie %s\n", VERSIE);

  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  pinMode(PA_EN, OUTPUT);
  digitalWrite(PA_EN, HIGH);
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  if(!SD.begin(SD_CS)){
    Serial.println("check SD kaart");
  }
  while(!dac.begin(IIC_DATA, IIC_CLK)){
    Serial.println("verbinding met de ES8388 (dac) mislukt");
    delay(1000);
  }

  Audio::audio_info_callback = my_audio_info;
  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT, I2S_MCLK);
  leesInstellingen();
  audio.setVolume(volume_gekozen);
  audio.setTone(laag_gekozen, midden_gekozen, hoog_gekozen);
  lees_CSV();

  netwerk = verbindWiFi();
  if(netwerk){
    keuze = gekozen;
    radio_gekozen();
  }
  else{
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PSWD);
    Serial.printf("Access point \"%s\" gestart, ga naar http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  }
  html_input();
}

/* --------------------- Loop --------------------- */
void loop(){
  if(herstarten && (millis() - herstart_tijd > 5000)){
    ESP.restart();
  }
  if(netwerk_opslaan){
    netwerk_opslaan = false;
    schrijfBestand(SD, "/ssid", nieuw_ssid.c_str());
    schrijfBestand(SD, "/pswd", nieuw_pswd.c_str());
    Serial.println("WiFi gegevens opgeslagen, herstart over 5 seconden");
    herstart_tijd = millis();
    herstarten = true;
  }
  if(stoppen){
    stoppen = false;
    mp3_modus = false;
    audio.stopSong();
  }
  if(eq_toepassen){
    eq_toepassen = false;
    if((laag_keuze   >= -40) && (laag_keuze   <= 6))  laag_gekozen   = laag_keuze;
    if((midden_keuze >= -40) && (midden_keuze <= 6))  midden_gekozen = midden_keuze;
    if((hoog_keuze   >= -40) && (hoog_keuze   <= 6))  hoog_gekozen   = hoog_keuze;
    if((volume_keuze >= 0)   && (volume_keuze <= 21)) volume_gekozen = volume_keuze;
    audio.setVolume(volume_gekozen);
    audio.setTone(laag_gekozen, midden_gekozen, hoog_gekozen);
    pref.putShort("laag", laag_gekozen);
    pref.putShort("midden", midden_gekozen);
    pref.putShort("hoog", hoog_gekozen);
    pref.putShort("volume", volume_gekozen);
  }
  if(volgend_mp3){
    volgend_mp3 = false;
    mp3_volgend();
  }
  if(schrijf_csv){
    schrijf_csv = false;
    schrijf_naar_csv();
  }
  if(lijst_maken){
    if(SD.exists("/songlijst0")){
      songlijsten = true;              // oude lijst: eerst verwijderen
      lijst_maken = false;
      keuze = gekozen;
    }
    else{
      mp3_lijst_maken_gekozen();
    }
  }
  if(speel_mp3){
    speel_mp3 = false;
    songlijsten = false;
    gekozen = KEUZE_MP3_SPELER;
    mp3_gekozen();
  }
  if(webradio){
    webradio = false;
    songlijsten = false;
    if(isGeldigeZender(keuze)){
      gekozen = keuze;
      pref.putShort("station", gekozen);
    }
    else{
      keuze = gekozen;
    }
    radio_gekozen();
  }
  if(kiezen && (millis() - wachttijd > 5000)){
    kiezen = false;                    // niet bevestigd: terug naar wat er speelt
    keuze = gekozen;
  }
  audio.loop();
  vTaskDelay(1);
}
