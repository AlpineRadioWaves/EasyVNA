# EasyVNA – Handbuch

**Version 0.6.3** · Firmware für NanoVNA-H und NanoVNA-H4 · Autor: OE4JHW ·
[youtube.com/@AH6UN_OE4JHW](https://youtube.com/@AH6UN_OE4JHW)

EasyVNA macht aus dem NanoVNA einen einfach bedienbaren Antennenanalysator im Stil
des RigExpert Stick Pro: Hochformat, große gut lesbare Werte, klare Messmodi statt
verschachtelter Menüs. EasyVNA basiert auf der Firmware NanoVNA-D von DiSlord und
steht unter der GNU GPL v3.

> English version: [MANUAL.md](MANUAL.md) · Änderungen je Version: [CHANGELOG.md](../CHANGELOG.md)

---

## Inhalt

1. [Welche Firmware-Datei?](#1-welche-firmware-datei)
2. [Firmware installieren](#2-firmware-installieren)
3. [Erste Schritte](#3-erste-schritte)
4. [Bedienung](#4-bedienung)
5. [Hauptmenü](#5-hauptmenü)
6. [Seite SWR](#6-seite-swr): Single, Multi, HAM, Free
7. [Seite TOOLS](#7-seite-tools): Bound, TDR, R&X, RLoss
8. [Seite CABLE](#8-seite-cable): StubT, cLen, cImp, cLoss
9. [Seite EXTRA](#9-seite-extra): Smith, S21, |Z|, Phase
10. [Seite SETUP](#10-seite-setup): Calib, Memory, Config, Info
11. [Frequenz eingeben](#11-frequenz-eingeben)
12. [Themes](#12-themes)
13. [USB-Betrieb und PC-Software](#13-usb-betrieb-und-pc-software)
14. [Fehlersuche](#14-fehlersuche)

---

## 1. Welche Firmware-Datei?

Die Firmware-Dateien tragen die Versionsnummer im Namen:

| Datei | Prozessor | Gerät |
|---|---|---|
| `EasyVNA_H_v0.6.3.bin` | STM32F072 | NanoVNA-H (2,8″ und viele 4″-Geräte) |
| `EasyVNA_H4_v0.6.3.bin` | STM32F303 | NanoVNA-H4 |

**Wählen Sie nach dem Prozessor, nicht nach der Beschriftung des Gehäuses.** Viele
Geräte mit 4″-Display, die als „H4“ verkauft werden, haben die Platine des NanoVNA-H
(STM32F072, 320×240 Pixel). Der Prozessor steht auf dem Chip auf der Platine. Mit
installiertem EasyVNA zeigt ihn SETUP → Info in der Zeile „Board“.

Mit der falschen Datei bleibt der Bildschirm weiß. Dann einfach die andere Datei flashen.

## 2. Firmware installieren

### Am einfachsten: Web Flasher

Mit Google Chrome oder Microsoft Edge am PC: **[EasyVNA-Webseite](https://alpineradiowaves.github.io/EasyVNA/#flasher)** öffnen, Tab **Web Flasher**,
NanoVNA in den DFU-Modus bringen (siehe unten, Schritt 1) und „Verbinden & Flashen“
klicken. Der Flasher erkennt den Prozessor und wählt die passende Datei selbst aus.
Einstellungen und Kalibrierungen im Gerät bleiben dabei erhalten.

Unter Windows braucht der Browser für „STM32 BOOTLOADER“ eventuell den Treiber „WinUSB“.
Er lässt sich mit dem Programm Zadig installieren.

### Mit dfu-util oder anderen Programmen

1. **DFU-Modus starten:** Gerät ausschalten, den Jog-Schalter **gedrückt halten** und
   einschalten. Der Bildschirm bleibt weiß (bei manchen Geräten dunkel), das Gerät meldet sich am PC als
   „STM32 BOOTLOADER“. Ist EasyVNA schon installiert, geht es auch über
   SETUP → Config → DFU.
2. **Flashen**, zum Beispiel mit `dfu-util`:

   ```
   dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D EasyVNA_H_v0.6.3.bin
   ```

   Alternativ geht es mit dem Firmware-Update von NanoVNA-App oder mit STM32CubeProgrammer
   (Verbindung „USB“, Startadresse 0x08000000).
3. Gerät aus- und einschalten.
4. **Neu kalibrieren** (SETUP → Calib, siehe [Kapitel 10](#calib)).

> **Wichtig beim NanoVNA-H:** EasyVNA nutzt den Flash anders als andere Firmware.
> Für das Programm ist mehr Platz reserviert, dafür gibt es nur 3 Speicherplätze.
> Nach dem Umstieg von einer anderen Firmware, oder von EasyVNA vor 0.3.5, sind
> gespeicherte Kalibrierungen ungültig oder verschoben. Bitte einmal neu kalibrieren.
> Die Einstellungen (Touch-Kalibrierung usw.) bleiben erhalten.

## 3. Erste Schritte

1. Nach dem Einschalten erscheint für 3 Sekunden der Startbildschirm. Ein Jog-Druck oder
   Tipp überspringt ihn, unter Config → Splash lässt er sich abschalten. Danach kommt das
   Hauptmenü. Mit einem langen Druck auf eine Kachel wird dieser Modus zum
   Startbildschirm (siehe [Favorit](#favorit)).
2. Stimmt die Touch-Bedienung nicht: SETUP → Config → Touch cal mit dem Jog-Schalter
   aufrufen und die beiden Kreuze antippen.
3. Kalibrieren: SETUP → Calib, den Anweisungen folgen (OPEN, SHORT, LOAD). Den
   Frequenzbereich stellt man vorher unter Config → Range ein.
4. Antenne anschließen (Port 1 / CH0) und z. B. SWR → HAM wählen.

<img src="images/splash.png" width="200"> <img src="images/menu_swr.png" width="200"> <img src="images/ham.png" width="200">

## 4. Bedienung

Der Stick Pro hat sechs Tasten, der NanoVNA einen Jog-Schalter und einen Touchscreen.
EasyVNA bildet die Tasten so ab:

| Stick Pro | NanoVNA |
|---|---|
| ◄ / ► | Jog nach links / rechts (gedrückt halten = wiederholen) |
| OK (Start/Stopp, Bestätigen) | Jog kurz drücken |
| Doppel-OK (Dauermessung) | Jog zweimal kurz drücken |
| Zurück / Hauptmenü | Jog lang drücken, oder **BACK**-Button links unten |
| − / + | linkes / rechtes Drittel des Bildschirms antippen |
| OK | Mitte des Bildschirms antippen |

Zusätzlich:

* **BACK** links unten auf jedem Bildschirm (außer dem Hauptmenü) führt zurück.
* Antippen der **Frequenz im Titel** (Single, Free & Co., StubT) öffnet die
  [Frequenzeingabe](#11-frequenz-eingeben).
* Gedrückt halten von − / + wiederholt die Funktion, z. B. schnelles Verstellen der Frequenz.
* Meldungen (Popups) schließt jeder Tastendruck oder ein Tipp.

**Anzeigen in den Diagrammen:**

* Orange Kurve: Messwert
* Rote gestrichelte Linie: Minimum (SWR) bzw. Maximum (S21)
* Weiße durchgezogene Linie: Marker in der Mitte (Mittenfrequenz)
* „L“ rechts oben: Dauermessung läuft
* Blinkender Punkt rechts oben (Single): Messung läuft

## 5. Hauptmenü

<img src="images/menu_swr.png" width="180"> <img src="images/menu_tools.png" width="180"> <img src="images/menu_cable.png" width="180"> <img src="images/menu_extra.png" width="180"> <img src="images/menu_setup.png" width="180">

Das Hauptmenü hat fünf Seiten mit je vier Einträgen. Sie erscheinen als Kacheln oder als
Liste (siehe unten):

| Seite | Kacheln |
|---|---|
| SWR | Single, Multi, HAM, Free |
| TOOLS | Bound, TDR, R&X, RLoss |
| CABLE | StubT, cLen, cImp, cLoss |
| EXTRA | Smith, S21, \|Z\|, Phase |
| SETUP | Calib, Memory, Config, Info |

* **Kachel starten:** antippen (startet beim Loslassen), oder mit Jog ◄ ► auswählen und drücken.
* **Seite wechseln:** die Pfeile **◄** / **►** unten links und rechts antippen, oder Jog
  lang drücken (nächste Seite). Antippen des Seitennamens blättert nicht.
* **Seitenname 2 Sekunden halten:** dreht das Bild um 180° (wird gespeichert, wie Config → Rotate).
* **Seitenname 5-mal schnell antippen:** schaltet zwischen **Kacheln** und **Liste** um
  (wird gespeichert). Die Liste zeigt die vier Einträge der Seite untereinander, jeweils mit
  einer kurzen Erklärung.

<img src="images/menu_swr.png" width="180"> <img src="images/menu_list.png" width="180">
* **Statuszeile oben:** kalibrierter Frequenzbereich (oder rot „NO CAL“) und Akkustand.

<a id="favorit"></a>
**Favorit = Startbildschirm**

<img src="images/menu_favorite.png" width="180">

* **Lang drücken** (2 Sekunden) auf eine Kachel macht sie zum Favoriten:
  Nach dem Einschalten startet das Gerät direkt in diesem Modus. Die Kachel bekommt einen
  kleinen Stern ★, kurz erscheint „Start: …“.
* **Nochmals lang drücken** auf die Favoriten-Kachel hebt das auf. Das Gerät startet wieder
  mit dem Hauptmenü („Start: Menu“).
* Funktioniert in der Kachel- und in der Listenansicht, für alle Einträge der Seiten SWR,
  TOOLS, CABLE und EXTRA. Mit dem Jog-Schalter geht
  es über Config → Start.

## 6. Seite SWR

### Single – alle Werte auf einer Frequenz

<img src="images/single_1.png" width="160"> <img src="images/single_2.png" width="160"> <img src="images/single_3.png" width="160"> <img src="images/single_4.png" width="160"> <img src="images/single_5.png" width="160">

Misst laufend auf einer Frequenz (Standard 7,100 MHz). Fünf Seiten:

| Seite | Werte |
|---|---|
| 1 | SWR (groß) und Return Loss (dB) |
| 2 | \|Z\|, R und X als Serienschaltung (Ω) |
| 3 | \|Z\|, L und C als Serienschaltung |
| 4 | \|Γ\| (Reflexionsfaktor), Rp und Xp als Parallelschaltung |
| 5 | Phase, Lp und Cp als Parallelschaltung |

* **◄ ►** oder Antippen von ◄ / ► unten: Seite wechseln
* **− / +**: Frequenz um 1 kHz ändern. Gedrückt halten beschleunigt auf 10 kHz,
  100 kHz und 1 MHz.
* **Frequenz oben antippen:** direkte Eingabe
* **OK**: Messung anhalten / fortsetzen

> **Negative L- oder C-Werte** zeigen wie beim Stick Pro, wie viel Induktivität bzw.
> Kapazität man hinzufügen muss, um den Blindanteil zu kompensieren.

### Multi – alle Bänder auf einen Blick

<img src="images/multi_scan.png" width="180"> <img src="images/multi.png" width="180"> <img src="images/multi_none.png" width="180">

Misst nacheinander alle Amateurfunkbänder und bewertet jedes Band mit Sternen:

| Sterne | SWR |
|---|---|
| ★★★★★ | 1,0 – 1,1 |
| ★★★★ | 1,1 – 1,15 |
| ★★★ | 1,15 – 1,3 |
| ★★ | 1,3 – 1,7 |
| ★ | 1,7 – 3,0 |

Bänder mit SWR über 3 werden nicht angezeigt. Zu jedem Ergebnis stehen das Band, die
Sterne, das kleinste SWR und dessen Frequenz.

* **◄ ►**: zwischen den gefundenen Bändern blättern
* **− / +**: das gewählte Band im HAM-Modus öffnen
* **OK**: neu messen

Wird keine Resonanz gefunden, ist das SWR überall über 3. Antenne und Kabel prüfen.

### HAM – SWR-Kurve eines Bandes

<img src="images/ham.png" width="180"> <img src="images/ham_long.png" width="180"> <img src="images/ham_short.png" width="180">

SWR-Kurve über ein Amateurfunkband (IARU Region 1): 2200 m, 630 m, 160 m, 80 m, 60 m,
40 m, 30 m, 20 m, 17 m, 15 m, 12 m, 11 m (CB), 10 m, 6 m, 2 m, 70 cm.

* Die dunklen Streifen links und rechts liegen außerhalb des Bandes. So sieht man eine
  Resonanz knapp neben dem Band.
* Unten steht das kleinste SWR (∧) und seine Frequenz, die rote Linie markiert es.
* **Längen-Hinweis** unter dem Titel, abhängig von der Resonanz (kleinstes SWR):
  * **OK** (grün): Resonanz in der mittleren Hälfte des Bandes
  * **too long, shorten by x %** (orange): Resonanz unter der Bandmitte, Antenne um etwa
    x % kürzen
  * **too short, lengthen by x %** (rot): Resonanz über der Bandmitte, Antenne um etwa
    x % verlängern
  * Ohne Prozentwert: Die Resonanz liegt außerhalb des Diagramms, nur die Richtung ist bekannt.

  Die Prozentangabe beruht darauf, dass Länge und Resonanzfrequenz umgekehrt proportional
  sind. Sie gilt für einfache Dipole und Groundplanes. Bei Antennen mit Spulen, Traps oder
  Kapazitätshüten ist die nötige Änderung oft anders: Am besten in kleinen Schritten kürzen
  und neu messen.
* **◄ ►** oder die **Pfeile links / rechts oben**: Band wechseln
* **− / +**: in den Free-Modus mit diesem Band wechseln
* **OK**: einmal messen. **Doppel-OK**: Dauermessung („L“), OK beendet sie.

### Free – freier Frequenzbereich

<img src="images/free.png" width="200">

Klassische SWR-Kurve über einen frei wählbaren Bereich. Oben stehen Mittenfrequenz ±
halbe Breite, z. B. „10.100±5M“.

* **◄ ►**: Mittenfrequenz verschieben (um 1/10 der Breite; gedrückt halten = schneller)
* **− / +**: Breite ändern (10 kHz … 1 GHz)
* **Titel antippen:** Mittenfrequenz direkt eingeben
* **OK** / **Doppel-OK**: einmal / dauernd messen
* Unten: SWR am Marker (weiße Linie in der Mitte) und kleinstes SWR (∧, rote Linie)

Free, Bound, R&X, RLoss, cLoss, Smith, S21, |Z| und Phase verwenden **dieselbe
Mittenfrequenz und Breite**. Man kann also zwischen diesen Ansichten wechseln, ohne
neu einzustellen.

## 7. Seite TOOLS

### Bound – Bandbreite unter einer SWR-Grenze

<img src="images/bound.png" width="180"> <img src="images/bound_fail.png" width="180">

Zeigt, in welchem Bereich das SWR unter einer Grenze bleibt.

* Farbbalken über den gemessenen Bereich: **grün** = SWR unter der Grenze,
  **rot** = darüber, weißer Strich = Mittenfrequenz
* **Lo / Hi**: untere und obere Grenzfrequenz („<“ bzw. „>“ = reicht über den
  gemessenen Bereich hinaus, dann die Breite vergrößern)
* **BW**: nutzbare Bandbreite, **SWR**: kleinstes SWR
* **− / +**: Grenze 1,5 · 2,0 · 2,5 · 3,0
* **◄ ►**: Mittenfrequenz verschieben. Die Breite stellt man im Free-Modus ein.
* Liegt das SWR überall über der Grenze, erscheint eine rote Meldung.

### TDR – Fehlerort auf dem Kabel

<img src="images/tdr.png" width="200">

Zeitbereichsreflektometrie: Reflexion über der Entfernung. Die rote Linie und der Wert
unten zeigen die Entfernung der stärksten Reflexion, typisch das Kabelende, eine
Steckverbindung oder einen Fehler.

* **− / +**: Messbereich 5, 10, 25, 50, 100, 200, 500 m
* **◄ ►**: Verkürzungsfaktor (VF) des Kabels, z. B. 66 % für RG-58/RG-213 (Vollpolyethylen),
  82 – 85 % für Schaumdielektrikum (z. B. Aircell, Ecoflex)
* **OK** / **Doppel-OK**: einmal / dauernd messen

### R&X – Widerstand und Blindanteil

<img src="images/rx.png" width="200">

R (orange) und X (weiß) über der Frequenz, die Skala passt sich automatisch an. Unten
stehen R und X am Marker. Bedienung wie bei Free.

### RLoss – Return Loss

<img src="images/rloss.png" width="200">

S11 in dB (0 bis −40 dB) über der Frequenz. Unten stehen der Return Loss am Marker
und der beste Wert. Bedienung wie bei Free.

## 8. Seite CABLE

Bei StubT, cLen und cImp sucht EasyVNA die erste λ/4-Resonanz des Kabels. Das Kabelende
kann **offen oder kurzgeschlossen** sein. Ergebnis grün = Messung erfolgreich, rote Meldung
„No resonance“ = keine Resonanz im Messbereich gefunden. **OK** misst neu.

### StubT – Stichleitung abstimmen

<img src="images/stubt.png" width="200">

Für λ/4-Stichleitungen (Sperrkreise, Filter).

* **Target**: Zielfrequenz. Titel antippen zum Eingeben, ◄ ► / − / + ändern sie um 0,1 %.
  Danach OK zum Messen.
* **Res**: gemessene Resonanzfrequenz der Leitung (Suche im Bereich Ziel ± 40 %)
* Ergebnis:
  * **OK** (grün): innerhalb von 0,5 % des Ziels
  * **cut x %** (orange): Leitung ist zu lang, um x % kürzen
  * **add x %** (rot): Leitung ist zu kurz, um x % länger machen

### cLen – Kabellänge

<img src="images/clen.png" width="200">

Berechnet die Länge aus der λ/4-Resonanz: Länge = VF · c / (4 · f).

* **◄ ► / − / +**: Verkürzungsfaktor (VF) einstellen. Das Ergebnis rechnet sofort neu.
* Messbereich etwa 0,5 m bis 400 m (bei VF 66 %)

### cImp – Kabelimpedanz

<img src="images/cimp.png" width="200">

Bestimmt den Wellenwiderstand Z0 des Kabels: Bei λ/8 (halbe Resonanzfrequenz) ist
der Betrag der Eingangsimpedanz gleich Z0. Typisch 50 Ω oder 75 Ω.

### cLoss – Kabeldämpfung

<img src="images/closs.png" width="200">

Dämpfung des Kabels (einfacher Weg) über der Frequenz, gemessen mit offenem oder
kurzgeschlossenem Ende: Dämpfung = Return Loss / 2. Unten steht der Wert am Marker.
Bedienung wie bei Free.

## 9. Seite EXTRA

Alle vier Ansichten werden wie Free bedient.

| | |
|---|---|
| <img src="images/smith.png" width="180"> | **Smith** – Smith-Diagramm von S11. Das weiße Quadrat ist der Marker in der Mitte des Bereichs, unten stehen R und X. |
| <img src="images/s21.png" width="180"> | **S21** – Durchgangsmessung Port 1 → Port 2 in dB (Filter, Dämpfungsglieder, Verstärker). Unten stehen der Wert am Marker und das Maximum. Für genaue Werte mit THRU kalibrieren. |
| <img src="images/zabs.png" width="180"> | **\|Z\|** – Betrag der Impedanz über der Frequenz |
| <img src="images/phase.png" width="180"> | **Phase** – Phase von S11 in Grad |

## 10. Seite SETUP

<a id="calib"></a>
### Calib – Kalibrierung mit Assistent

<img src="images/calib_1.png" width="160"> <img src="images/calib_2.png" width="160"> <img src="images/calib_3.png" width="160"> <img src="images/calib_4.png" width="160">

Der Assistent führt Schritt für Schritt durch die Kalibrierung:

1. **Connect OPEN** – Leerlauf-Standard an Port 1, dann **OK**
2. **Connect SHORT** – Kurzschluss an Port 1, dann **OK**
3. **Connect LOAD** – 50-Ω-Abschluss an Port 1, dann **OK**
4. **Connect THRU** – Port 1 mit Port 2 verbinden, dann **OK**. Mit **Skip** überspringen,
   wenn nur Antennen gemessen werden.
5. **Calibration saved** – die Kalibrierung ist automatisch im aktuellen Speicherplatz
   gespeichert (Platz 1, wenn noch keiner benutzt wurde). **OK** führt zurück ins Hauptmenü.

* Die Leiste **O S L T** zeigt den Fortschritt: grün = erledigt.
* **BACK** bricht ab und lädt die zuvor gespeicherte Kalibrierung wieder.
* Der Frequenzbereich wird unter **Config → Range** eingestellt (50 kHz bis 60, 200, 450,
  900 oder 1500 MHz). Ein kleinerer Bereich ergibt bei HF-Messungen genauere Werte.
* Außerhalb des kalibrierten Bereichs sind die Messwerte ungenau. Der Bereich steht im
  Hauptmenü oben in der Statuszeile.

### Memory – Speicherplätze

<img src="images/memory.png" width="200">

Speichert und lädt Kalibrierung und Einstellungen. Der NanoVNA-H hat 3 Plätze, der
NanoVNA-H4 hat 7.

* **Load n**: Platz laden, **Save n**: aktuellen Stand speichern
* Rechts steht der kalibrierte Bereich des Platzes oder „empty“. Der Stern (*) markiert
  den aktuell benutzten Platz, in den auch der Kalibrier-Assistent speichert.

### Config – Einstellungen

<img src="images/config.png" width="180"> <img src="images/config_2.png" width="180"> <img src="images/datetime.png" width="180">

| Zeile | Funktion |
|---|---|
| Range | Frequenzbereich der Kalibrierung |
| Theme | Farbschema (siehe [Themes](#12-themes)) – wird sofort gespeichert |
| Rotate | Bild um 180° drehen – wird sofort gespeichert (auch: Seitennamen im Hauptmenü 2 s halten) |
| IF BW | Messbandbreite: kleiner = genauer und rauschärmer, aber langsamer |
| VF | Verkürzungsfaktor für TDR und cLen |
| Start | Bildschirm nach dem Einschalten: Menu oder eine Kachel (wie [Favorit](#favorit)) – wird sofort gespeichert |
| Splash | Startbildschirm (3 s) ein / aus – wird sofort gespeichert |
| Date/Time | Untermenü für Jahr, Monat, Tag, Stunde, Minute |
| Bright | Helligkeit (nur NanoVNA-H4) |
| Touch cal | Touch-Kalibrierung: die zwei Kreuze antippen |
| DFU | Firmware-Update-Modus (Neustart nötig zum Verlassen) |
| Save | IF BW, VF und Helligkeit dauerhaft speichern (VF zusammen mit dem aktuellen Speicherplatz) |

Bedienung der Listen: **◄ ►** Zeile wählen, **OK** ausführen bzw. Wert weiterschalten,
**− / +** Wert ändern. Eine Zeile antippen wählt sie aus. Ein weiterer Tipp auf die
gewählte Zeile wirkt links als −, in der Mitte als OK und rechts als +. Kleine Pfeile
oben bzw. unten zeigen weitere Zeilen an.

### Info

<img src="images/info.png" width="200">

Version, Board (Prozessor) und Autor.

## 11. Frequenz eingeben

<img src="images/freq_edit.png" width="200">

Öffnet sich durch Antippen der Frequenz im Titel. Die Frequenz besteht aus 7 Stellen
(MHz.kHz, z. B. 0007.100 = 7,100 MHz).

* Eine **Ziffer antippen** wählt sie aus, **Jog drücken** springt zur nächsten Ziffer.
* **◄ ►**, **− / +** oder Antippen oberhalb / unterhalb der Ziffern: Wert ändern
* **OK** (rechts unten) oder **Doppel-OK**: übernehmen
* **BACK**: abbrechen

## 12. Themes

<img src="images/menu_swr.png" width="160"> <img src="images/theme_bw.png" width="160"> <img src="images/theme_wb.png" width="160"> <img src="images/theme_green.png" width="160">

Unter Config → Theme:

| Theme | Aussehen |
|---|---|
| Orange | Orange auf Schwarz (Standard) |
| Black/White | Schwarz auf Weiß – gut lesbar im Sonnenlicht |
| White/Black | Weiß auf Schwarz |
| Green | Hellgrün auf Schwarz, wie das Original-Display des Stick Pro |

Rot (Minimum, Warnungen) und Grün (gute Ergebnisse) bleiben in allen Themes erhalten.

## 13. USB-Betrieb und PC-Software

### Web App (im Browser)

Auf der **[EasyVNA-Webseite](https://alpineradiowaves.github.io/EasyVNA/#app)** gibt es den Tab
**Web App**: dieselben Funktionen wie EasyVNA Desktop (Screen Mirror und Measure), ohne
Installation. Sie läuft in Google Chrome, Microsoft Edge und anderen Chromium-Browsern am PC
(Web Serial). **Connect** klicken und den NanoVNA wählen; **Demo device** zeigt alles ohne
Gerät. Messdaten (.s1p, .s2p, .csv) und Bilder landen im Download-Ordner.

### EasyVNA Desktop

Für Windows, macOS und Linux gibt es das Programm **EasyVNA Desktop** (Ordner
[`desktop/`](../desktop/)). Es braucht **EasyVNA ab Firmware 0.6.3** für die Fernbedienung;
mit anderer NanoVNA-D-Firmware zeigt es nur den Bildschirm.

**Screen Mirror** – der Bildschirm des NanoVNA live am PC:

![Screen Mirror](images/desktop_mirror.png)

- **Klick** auf das Bild = Antippen am Gerät. **Maustaste halten** = langer Druck
  (z. B. 2 s für die Favoriten-Kachel; ein Ring zeigt die Haltezeit).
- **Mausrad** = + / −, Tasten **◀ OK ▶ − BACK +** wie beim Jog-Schalter.
  Tastatur: Pfeiltasten, Enter = OK, Esc = BACK.
- **Zoom** 1×–4×, **Save PNG** speichert den Bildschirm (Pixel scharf, in der Zoomgröße),
  **Copy** legt ihn in die Zwischenablage – ideal für Videos und Anleitungen.
- Der PC tippt erst, wenn die Maustaste losgelassen wird, dann mit der gehaltenen Dauer.

**Measure** – Messen und Auswerten am PC:

![Messung am PC](images/desktop_ham.png)

- Bereich mit **Start / Stop** (z. B. `7.1M`, `7100k`, `145M`) oder **HAM band** wählen;
  das Band wird im Diagramm hinterlegt. **Points** bis 2001 (wird in Stücken zu 101
  Punkten gemessen). **Sweep** (F5) misst einmal, **Continuous** fortlaufend.
- Diagramme: **SWR, Return loss, R + jX, |Z|, Phase, Smith, S21** (S21 nur mit
  „Measure S21“ und Port 2).
- **Marker**: ins Diagramm klicken oder die Linie ziehen; zeigt SWR, RL, Z, |Z|, L bzw. C,
  Phase, |Γ| und S21. „At min SWR“ setzt ihn auf das SWR-Minimum.
- **Result**: Minimum, Bereich mit SWR < 2 und – bei gewähltem HAM-Band – derselbe
  Hinweis wie am Gerät: *too long, shorten* / *too short, lengthen* / *OK*.
- **Keep as reference** zeigt die aktuelle Kurve grau gestrichelt zum Vergleich
  (z. B. vor und nach dem Kürzen der Antenne).
- **Save…** als Touchstone **.s1p / .s2p** oder **.csv** (Trennzeichen `;`),
  **Open…** lädt .s1p/.s2p, **Save chart as PNG** speichert das Diagramm.
- Nach der Messung stellt das Programm den Messbereich des Geräts wieder her; das Gerät
  misst danach selbst weiter.

![SWR über 1–30 MHz](images/desktop_swr.png)

**Demo:** In der Port-Liste steht immer „Demo device“ – ein simulierter NanoVNA zum
Ausprobieren ohne Hardware.

**Installation:** fertige Programme (Windows .exe, macOS .app, Linux) entstehen über
GitHub Actions, siehe [desktop/README.md](../desktop/README.md). Oder mit Python 3.9+:

```
cd desktop
pip install -r requirements.txt
python run.py
```

Linux: Benutzer muss Zugriff auf `/dev/ttyACM0` haben (`sudo usermod -aG dialout $USER`,
danach neu anmelden).

### Andere Programme

Die USB-Schnittstelle von NanoVNA-D bleibt erhalten. **NanoVNA-Saver** oder
**NanoVNA-App** können messen, Daten auslesen und Kalibrierungen verwalten. Es kann immer
nur **ein** Programm den Port offen haben.

Zusätzliche Befehle von EasyVNA (ab 0.6.3): `easy` (Version und Bildgröße),
`capture` (Bildschirm im Hochformat, RGB565), `etap x y [ms]` (Antippen),
`ekey left|right|minus|plus|ok|back|double` (Tasten), `ecap [n]` (Bildschirm gepackt, nur bei Änderung).

## 14. Fehlersuche

| Problem | Lösung |
|---|---|
| Bildschirm bleibt nach dem Flashen weiß | Falsche Datei: die andere (_H bzw. _H4) flashen, siehe [Kapitel 1](#1-welche-firmware-datei) |
| Antippen trifft die falsche Stelle | Mit dem Jog-Schalter SETUP → Config → Touch cal aufrufen und die Kreuze antippen |
| „NO CAL“ in der Statuszeile | SETUP → Calib durchführen |
| Messwerte unplausibel | Liegt die Frequenz im kalibrierten Bereich (Statuszeile)? Ggf. Range anpassen und neu kalibrieren |
| Multi findet nichts | SWR ist überall über 3: Antenne, Kabel und Stecker prüfen |
| cLen / StubT / cImp: „No resonance“ | Kabel zu lang oder zu kurz für den Messbereich, oder das Ende ist weder offen noch kurzgeschlossen |
| Bild steht auf dem Kopf | Im Hauptmenü den Seitennamen unten 2 Sekunden halten, oder SETUP → Config → Rotate |
| Hauptmenü zeigt eine Liste statt Kacheln (oder umgekehrt) | Seitennamen unten 5-mal schnell antippen |
| Seite lässt sich durch Antippen des Namens nicht wechseln | Seiten wechseln nur mit den Pfeilen ◄ / ► links und rechts davon |
| PC-Programm: „No connection“ | Gerät eingeschaltet und nicht im DFU-Modus? Anderes Programm (NanoVNA-Saver …) schließen. Linux: Gruppe `dialout` |
| PC-Programm: Klicks bewirken nichts | Firmware ab 0.6.3 flashen; ältere Versionen zeigen nur das Bild |

---

EasyVNA © 2026 OE4JHW · basiert auf [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D)
von Dmitry (DiSlord) und der NanoVNA-Firmware von TAKAHASHI Tomohiro (edy555) ·
Lizenz GNU GPL v3
