# EasyVNA TNG – Handbuch

**Version 0.4.9** · Firmware für den NanoVNA-F V2 (Rev.D, AT32F403A) · Autor: OE4JHW ·
[youtube.com/@AH6UN_OE4JHW](https://youtube.com/@AH6UN_OE4JHW)

EasyVNA TNG macht aus dem NanoVNA-F V2 einen einfach bedienbaren Antennenanalysator mit
einer Oberfläche im LCARS-Stil: Hochformat 480 × 800, große Werte, Kacheln statt
verschachtelter Menüs, bedienbar per Touch oder mit den drei Tasten. EasyVNA TNG steht unter
der GNU GPL v3.

> **Version 0.4.9.** Version 0.4.5 wurde auf einem echten NanoVNA-F V2 Rev.D getestet, mit S21-Messung,
> Erinnerung ans Kalibrieren, SWR-Warnton und Start-Fanfare (nur der Bildschirm-Spiegel der Web App ist
> noch in Arbeit). 0.4.5 macht die Kalibrierung genauer: **nach dem Update bitte neu kalibrieren.** Neu in 0.4.6
> ist der Antenna calculator – am Gerät noch nicht geprüft. 0.4.7 (RF CHECK, Start-Fanfare) ist auf Rev.D geprüft.
> 0.4.8 korrigiert das Vorzeichen von X und der Phase (Kabellänge auf Rev.D geprüft); die neue
> Akku-Anzeige ist am Gerät noch nicht geprüft. 0.4.9: neuer SWR-Warnton in Stufen, auf Rev.D geprüft. Der
> Test-Build für Rev.C ist weiterhin ungetestet. Der Bootloader wird nie verändert –
> mit der Original-Firmware (`update.bin` von SYSJOINT) kommst du jederzeit zurück.

> English version: [MANUAL.md](MANUAL.md) · Für NanoVNA-H und H4 gibt es
> [EasyVNA H & H4](../../docs/HANDBUCH.md).

<img src="images/splash.png" width="200"> <img src="images/main.png" width="200"> <img src="images/ham_analog.png" width="200">

---

## Inhalt

1. [Welches Gerät?](#1-welches-gerät)
2. [Installieren](#2-installieren)
3. [Erster Start](#3-erster-start)
4. [Bedienung](#4-bedienung)
5. [Hauptmenü](#5-hauptmenü)
6. [SINGLE – eine Frequenz](#6-single--eine-frequenz)
7. [MULTI – alle Bänder auf einem Schirm](#7-multi--alle-bänder-auf-einem-schirm)
8. [HAM – Amateurfunkbänder](#8-ham--amateurfunkbänder)
9. [SWR-Anzeige: Zahl, Zeiger, Balken](#9-swr-anzeige-zahl-zeiger-balken)
10. [FREE – beliebiger Bereich](#10-free--beliebiger-bereich)
11. [ASSIST – SWR-Prüfung für alle](#11-assist--swr-prüfung-für-alle)
12. [CABLE – Kabel messen](#12-cable--kabel-messen)
13. [S21 – Durchgang messen](#13-s21--durchgang-messen)
14. [ANTENNA CALCULATOR – Antennen berechnen](#14-antenna-calculator--antennen-berechnen)
15. [Kalibrieren](#15-kalibrieren)
16. [Frequenz eingeben](#16-frequenz-eingeben)
17. [SETUP](#17-setup)
18. [Themes und Drehen](#18-themes-und-drehen)
19. [USB](#19-usb)
20. [Fehlersuche](#20-fehlersuche)

---

## 1. Welches Gerät?

Nur **NanoVNA-F V2, Revision D, mit Artery-Prozessor AT32F403A** (4,3″-Touchscreen, 480 × 800,
50 kHz – 3 GHz).

| Gerät | Läuft EasyVNA TNG? |
|---|---|
| NanoVNA-F V2 **Rev.D** (AT32F403A) | **ja**, getestet |
| NanoVNA-F V2 Rev.C (GigaDevice-Prozessor) | nein – anderer Prozessor, andere Speicheraufteilung |
| NanoVNA-F **V3** (1 MHz – 6 GHz) | nein – andere Frequenz-Synthesizer, anderer Frequenzbereich, andere Hintergrundbeleuchtung. Eine V3-Version ist möglich, sobald ein Testgerät da ist. |
| erster NanoVNA-F (STM32F103) | nein – mit 64 KB zu wenig Arbeitsspeicher und eine andere Messtechnik |

Die V2-Datei **nicht** auf andere Geräte spielen.

Für NanoVNA-H und NanoVNA-H4 gibt es die eigene Firmware **EasyVNA H & H4**.

## 2. Installieren

Der NanoVNA-F V2 hat einen eigenen Bootloader, der sich am PC als USB-Laufwerk meldet und eine
Datei `update.bin` übernimmt. **Der Bootloader selbst wird nie verändert.**

### Am einfachsten: Web Flasher

1. In Chrome oder Edge am PC <https://alpineradiowaves.github.io/EasyVNA/#flasher> öffnen.
2. Unter **Gerät** „NanoVNA-F V2 (Rev.D) – EasyVNA TNG“ wählen.
3. Am NanoVNA die **mittlere Taste halten**, USB anstecken und einschalten – ein Laufwerk erscheint.
4. **„update.bin auf das Laufwerk speichern …“** klicken, im Dialog das Laufwerk des NanoVNA
   wählen und speichern. Der Dateiname muss `update.bin` bleiben.
5. Laufwerk auswerfen, Gerät aus- und wieder einschalten.

### Von Hand

1. `EasyVNA-TNG-FV2-0.4.9.bin` herunterladen und in **`update.bin`** umbenennen
   (unter Windows zuerst die Dateiendungen einblenden, sonst entsteht `update.bin.bin`).
2. Mittlere Taste halten, USB anstecken, einschalten.
3. `update.bin` auf das Laufwerk kopieren, auswerfen, aus- und einschalten.

### Zurück zur Original-Firmware

Genauso, mit der `update.bin` von SYSJOINT. Einstellungen und Kalibrierungen von EasyVNA TNG
liegen in einem eigenen Speicherbereich und stören die Original-Firmware nicht.

## 3. Erster Start

1. **Touch-Kalibrierung:** drei gelbe Kreuze nacheinander genau in der Mitte antippen
   (Fingernagel oder Stift). Jede Taste überspringt.
2. **Boot-Screen** (3 s, antippen überspringt): Siegel „United Federation of Radio
   Operators“ mit deinem Rufzeichen, darunter der Startbalken und was als Nächstes kommt.
3. **IARU-Region:** Region 1, 2 oder 3 wählen – sie legt die Bandgrenzen im HAM-Modus fest.
4. **„Who are you?“:** HAM CALLSIGN oder CB SKIP eingeben – erscheint danach im Boot-Screen.

<img src="images/splash_callsign.png" width="200"> <img src="images/region.png" width="200"> <img src="images/first_start.png" width="200">

Bei Region und Rufzeichen gibt es jeweils **LATER**. Dann kommt genau diese Frage beim nächsten
Einschalten wieder; bis dahin rechnet HAM mit Region 1. Beides lässt sich jederzeit im
[SETUP](#17-setup) ändern.

Danach: **Kalibrieren** (TOOLS → CALIB, siehe [Kapitel 15](#15-kalibrieren)).

## 4. Bedienung

**Touch:** Kacheln, Seitenknöpfe und Werte antippen. Die Seitenleiste links wechselt je nach
Bildschirm; der oberste Knopf ist fast immer **BACK**.

**Tasten:**

| Taste | Wirkung |
|---|---|
| links / rechts | wie die Pfeilknöpfe der Seitenleiste; im Hauptmenü: vorige / nächste Seite |
| Mitte kurz | Hauptaktion des Bildschirms (z. B. HOLD, MEASURE, Ansicht wechseln); im Hauptmenü: Favorit öffnen |
| Mitte lang (0,6 s) | zurück ins Hauptmenü |

**Ecken des Hauptmenüs:**
- links oben **DISPLAY**: Bildschirm um 180° drehen (mit Rückfrage)
- links unten **THEME**: Farbschema wählen

## 5. Hauptmenü

<img src="images/main.png" width="200"> <img src="images/main_tools.png" width="200"> <img src="images/main_extra.png" width="200">

Die Seitenleiste wählt die Seite:

| Seite | Kacheln |
|---|---|
| **SWR** | SINGLE · MULTI · HAM · FREE |
| **TOOLS** | CALIB (Kalibrier-Assistent) · [ASSIST](#11-assist--swr-prüfung-für-alle) (SWR-Prüfung Schritt für Schritt) · [CABLE](#12-cable--kabel-messen) (Länge, Dämpfung, Z0, Fehlerort) · Punkte pro Sweep (51/101/201, antippen wechselt) |
| **EXTRA** | [S21](#13-s21--durchgang-messen) (Durchgang Port 1 → Port 2) · USB-Status · [ANTENNA](#14-antenna-calculator--antennen-berechnen) (Antennen-Rechner) |
| **SETUP** | öffnet das [SETUP](#17-setup) |

Unter den Kacheln: Sweep-Bereich des Geräts und Kalibrierstatus (welche Bereiche kalibriert
sind). Ganz unten (auch im SETUP) der **Akku**: Symbol mit Balken, Ladestand in Prozent und
Spannung. Blau über 50 %, gelb ab 20 %, rot darunter. Der Prozentwert kommt aus einer typischen
Entladekurve eines Li-Ion-Akkus (4,2 V = 100 %, 3,3 V = 0 %), er ist ein Richtwert. An USB steht statt
der Prozente „USB“ mit gestreiftem Symbol, weil die Spannung beim Laden höher ist als der Ladestand.

### Favorit

<img src="images/hold_bar.png" width="200"> <img src="images/favorite_set.png" width="200">

Eine Kachel **2 Sekunden halten** – ein weißer Balken läuft mit. Danach trägt die Kachel einen
**★** und öffnet sich bei jedem Einschalten direkt nach dem Boot-Screen. Nochmals 2 s halten
entfernt den Favoriten. Möglich bei SINGLE, MULTI, HAM, FREE, CALIB und ASSIST.

## 6. SINGLE – eine Frequenz

<img src="images/single.png" width="200"> <img src="images/single_analog.png" width="200">

Misst laufend auf einer Frequenz: **SWR** groß, darunter ein Balken (blau bis 1,5, gelb bis 2,
rot darüber), **Z** (R ± jX), **|Z|**, **RL** (Rückflussdämpfung), **L oder C** und **Phase**.
Die Messwerte stehen in großer Schrift; ist ein Wert einmal sehr lang (z. B. eine hohe Impedanz),
nimmt die Anzeige automatisch die nächstkleinere Schrift, damit nichts über den Rand läuft.

| Knopf | Wirkung |
|---|---|
| ◀ / ▶ | Frequenz um die Schrittweite ändern |
| STEP | Schrittweite: 100 Hz · 1 kHz · 10 kHz · 100 kHz · 1 MHz |
| ENTER | Frequenz eintippen (auch: oben auf die Frequenz tippen) |

Auf den SWR-Wert tippen wechselt die [Anzeige](#9-swr-anzeige-zahl-zeiger-balken): Zahl → Zeiger → Balken. Der Wert wird über mehrere Messungen gemittelt und ändert sich erst bei einer echten Änderung – die Ziffern zappeln nicht.

### SWR-Warnton (SINGLE, HAM, ASSIST)

<img src="images/single.png" width="200"> <img src="images/single_alarm_off.png" width="200">

Ab der eingestellten Grenze (Standard **1,5**) piept das Gerät – je schlechter das SWR, desto
schneller. So hört man beim Abstimmen, ob es besser wird:

| SWR | Ton |
|---|---|
| 1,5 – 2,0 | langsam, alle 1,5 s |
| 2,0 – 2,5 | alle 0,8 s |
| 2,5 – 3,0 | alle 0,4 s |
| ab 3,0 | Dauerton |

Fällt das SWR unter die Grenze, ist sofort Ruhe. In **HAM** zählt das beste SWR im Band.

Der Knopf **ALARM ON / ALARM OFF** links unten schaltet den Ton im jeweiligen Mode ein oder aus
(SINGLE, HAM und ASSIST getrennt, bleibt gespeichert); dasselbe geht unter SETUP → **SOUND**.
Ab welcher Stufe es piept, stellt man unter SETUP → SOUND → **SWR ALARM FROM** ein: 1,5 / 2,0 / 2,5 / 3,0
(bei 3,0 kommt nur der Dauerton).
In **ASSIST** kommt statt des Dauerpiepsens ein Ton beim Ergebnis: zwei steigende bei gut, ein
längerer bei teilweise gut, drei kurze bei schlecht. Alle Töne liegen um 2,9 kHz, dort ist der
Summer am lautesten.

## 7. MULTI – alle Bänder auf einem Schirm

<img src="images/multi.png" width="200"> <img src="images/multi_vhf.png" width="200">

Alle Bänder auf einem Schirm, umschaltbar mit den beiden Knöpfen unten:

- **HF:** 160 · 80 · 60 · 40 · 30 · 20 · 17 · 15 · 12 · **11** · 10 m – das 11-m-CB-Band
  (26,965–27,405 MHz, Kanäle 1–40) ist mit dabei und gelb markiert.
- **VHF / UHF:** alle Amateurfunkbänder von 6 m bis 3 GHz der eingestellten IARU-Region –
  Region 1: 6 m · 4 m · 2 m · 70 cm · 23 cm · 13 cm; Region 2: 6 m · 2 m · 1,25 m · 70 cm ·
  33 cm · 23 cm · 13 cm; Region 3: 6 m · 2 m · 70 cm · 23 cm · 13 cm.

Jedes Band wird reihum mit 21 Punkten gemessen; die Zeile zeigt das **tiefste SWR im Band**
(blau bis 1,5, gelb bis 2, rot darüber), einen kurzen **Balken** und die **Frequenz** dieses
Minimums. Ideal für Mehrbandantennen.

Beim Öffnen erinnert ein kurzer Hinweis „TAP ON A BAND FOR DETAILS“ daran. **Ein Band antippen** öffnet es im HAM-Modus mit Kurve und Details. **BACK** führt von dort
zurück zu MULTI, erst ein weiteres BACK ins Hauptmenü. **HOLD** (oder mittlere Taste) hält die
Messung an. Die Wahl HF oder VHF/UHF bleibt gespeichert.

## 8. HAM – Amateurfunkbänder

<img src="images/ham_40m.png" width="200"> <img src="images/ham_bands.png" width="200"> <img src="images/ham_20m.png" width="200">

Misst ein ganzes Amateurfunkband (mit etwas Rand) und zeigt:

- **SWR** am tiefsten Punkt und die Frequenz dazu
- die **Bewertung**: ANTENNA OK · IN BAND, RESONANCE BELOW BAND (Antenne zu lang),
  RESONANCE ABOVE BAND (Antenne zu kurz), IN BAND · SWR HIGH oder NO MATCH IN RANGE
- die **SWR-Kurve** 1 … 3, das Band dunkel hinterlegt
- **Z** und **RL** am Minimum, **SWR<2**: der Bereich mit SWR unter 2

| Knopf | Wirkung |
|---|---|
| ◀ / ▶ | voriges / nächstes Band |
| **BANDS** (oben rechts) | Bandauswahl: alle Bänder der Region als Kacheln, antippen wählt (auch: auf „BAND …“ tippen) |
| ZOOM | weiter Ausschnitt (Band ± eine Bandbreite) ein / aus |
| HOLD | Messung anhalten / weiter |

Die Bänder richten sich nach der **IARU-Region** (SETUP → IARU). Die Grenzen sind die
Zuweisungen, die in den meisten Ländern der Region gelten; einzelne Länder weichen ab.

| Band | Region 1 | Region 2 | Region 3 |
|---|---|---|---|
| 160 m | 1,810–2,000 | 1,800–2,000 | 1,800–2,000 |
| 80 m | 3,500–3,800 | 3,500–4,000 | 3,500–3,900 |
| 60 m | 5,3515–5,3665 | 5,3515–5,3665 | 5,3515–5,3665 |
| 40 m | 7,000–7,200 | 7,000–7,300 | 7,000–7,200 |
| 30 / 20 / 17 / 15 / 12 / 10 m | gleich | gleich | gleich |
| 6 m | 50–52 | 50–54 | 50–54 |
| 4 m / 1,25 m | 4 m: 70,0–70,5 | 1,25 m: 222–225 | – |
| 2 m | 144–146 | 144–148 | 144–148 |
| 70 cm | 430–440 | 420–450 | 430–440 |
| 33 cm | – | 902–928 | – |
| 23 cm / 13 cm | gleich | gleich | gleich |

(Frequenzen in MHz.) Region 1 hat 16 Bänder, Region 2 hat 17, Region 3 hat 15.

## 9. SWR-Anzeige: Zahl, Zeiger, Balken

<img src="images/ham_40m.png" width="200"> <img src="images/ham_analog.png" width="200"> <img src="images/ham_bar.png" width="200">

In **HAM** und **SINGLE** auf den SWR-Wert tippen – die Anzeige wechselt reihum:

1. **Zahl** – groß und digital
2. **Zeiger** – wie bei einer klassischen SWR-Messbrücke; Skala 1 · 1,2 · 1,5 · 2 · 3 · 5 · ∞,
   farbig (blau bis 1,5, gelb bis 2, rot darüber). Die Skala bleibt stehen, nur die Nadel bewegt sich.
3. **Balken** – breite Segmentanzeige über die ganze Bildschirmbreite, gleiche Skala und Farben;
   es werden nur die Segmente neu gezeichnet, die sich ändern.

Zeiger und Balken laufen gleichmäßig mit dem Reflexionsfaktor – der wichtige Bereich 1 bis 2 ist
breit, hohe Werte rücken rechts zusammen. Der Zahlenwert steht jeweils klein dabei.

<img src="images/single_bar.png" width="200">

Die Wahl gilt für HAM und SINGLE gemeinsam und bleibt gespeichert.

**Ruhige Werte:** HAM mittelt jeden Messpunkt über mehrere Sweeps, SINGLE über viele Einzelmessungen.
Angezeigte Zahlen und die Frequenz des Minimums ändern sich erst, wenn sich der Messwert wirklich
ändert (etwa 1 %), nicht bei jedem kleinen Rauschen.

## 10. FREE – beliebiger Bereich

<img src="images/free_swr.png" width="200"> <img src="images/free_smith.png" width="200"> <img src="images/free_rx.png" width="200">

Sweep über einen frei gewählten Bereich. **Oben auf „FREE · … MHZ“ tippen**, dann Start- und
Stoppfrequenz eingeben.

| Knopf | Ansicht |
|---|---|
| SWR | SWR-Kurve 1 … 5 |
| SMITH | Smith-Diagramm |
| R / X | Widerstand (orange) und Blindwiderstand (blau), Skala automatisch |
| MARK | Marker auf das tiefste SWR |

Den **Marker** (gelb) setzt man durch Antippen des Diagramms oder mit den Tasten ◀ / ▶; die
mittlere Taste wechselt die Ansicht. Darunter für den Marker: Frequenz, Z, SWR, RL, L oder C.

## 11. ASSIST – SWR-Prüfung für alle

<img src="images/assist_intro.png" width="200"> <img src="images/assist_bands.png" width="200"> <img src="images/assist_40m.png" width="200"> <img src="images/assist_17m.png" width="200">

Für alle, die nur wissen wollen: **Passt meine Antenne?** TOOLS → **ASSIST**.

1. Der erste Schirm sagt, was zu tun ist: **Sender aus** (nie in das Gerät senden!),
   Antennenkabel an **Port 1** (linke Buchse oben), Hände weg von der Antenne. **NEXT**.
2. Das **Band** antippen – alle Bänder der IARU-Region und das 11-m-CB-Band (gelb).
3. Das Gerät misst ein paar Sekunden: das Band selbst und ±22 % darum herum (dort findet es die
   Resonanz einer zu langen oder zu kurzen Antenne). Jede Messung zweimal, gemittelt.
4. Das **Ergebnis** in einfachen Worten:

| Anzeige | Bedeutung |
|---|---|
| **VERY GOOD** (blau) | SWR im ganzen Band unter 1,5 |
| **GOOD** (blau) | SWR im ganzen Band unter 2 – man kann überall senden |
| **PARTLY GOOD** (gelb) | nur ein Teil des Bands unter 2; zeigt von wo bis wo und ob länger oder kürzer hilft |
| **ANTENNA TOO LONG / TOO SHORT** (rot) | die beste Stelle liegt neben dem Band: um wie viel % kürzen oder verlängern, bei einem Halbwellen-Dipol ungefähr wie viele cm je Seite, und wo die beste Stelle jetzt ist. Bei mehr als 10 % Abweichung kommt die Frage, ob es eine Antenne für ein anderes Band ist |
| **NOT MATCHED** (rot) | keine gute Stelle in der Nähe: Tuner verwenden, Kabel, Stecker, Radials oder Erde prüfen |
| **NO MATCH** / **SHORT CIRCUIT?** (rot) | SWR überall sehr hoch: falsche Antenne, Kabel nicht angeschlossen oder Kurzschluss |

Darunter das SWR am **Anfang, in der Mitte und am Ende** des Bands, farbig wie eine Ampel, und
eine kurze Erklärung, was die Zahlen bedeuten. **AGAIN** misst nochmal (z. B. nach dem Kürzen),
**OTHER BAND** wählt ein anderes Band, **BACK** geht einen Schritt zurück, **EXIT** (unterster Knopf der Seitenleiste, ab dem zweiten Schirm) direkt ins Hauptmenü.

Ohne Kalibrierung erinnert der erste Schirm daran; für genaue Werte vorher
[kalibrieren](#15-kalibrieren). Die cm-Angabe ist ein Richtwert – lieber in kleinen Schritten
kürzen und nachmessen.

## 12. CABLE – Kabel messen

<img src="images/cable_length.png" width="200"> <img src="images/cable_loss.png" width="200"> <img src="images/cable_z0.png" width="200"> <img src="images/cable_fault.png" width="200">

TOOLS → **CABLE**. Das Kabel kommt an **Port 1**, das **ferne Ende bleibt offen** (oder wird
kurzgeschlossen) – das ganze Signal kommt dann zurück. Links wählt man die Messung, **MEASURE**
(oder die mittlere Taste) misst. Oben rechts **VF**, der Verkürzungsfaktor des Kabels: antippen
wechselt durch RG58/RG213/RG174 (0,66), H155/RG8X (0,79), Aircell 7/H2000 (0,83),
LMR400/Aircom (0,85), Ecoflex 10/15 (0,86) und Luft (1,00 = elektrische Länge).

| Knopf | Was gemessen wird |
|---|---|
| **LENGTH** | Länge aus der Laufzeit (Phasenverlauf über einen breiten Sweep), dazu die elektrische Länge und die Frequenz, bei der das Kabel λ/4 lang ist. Ein falscher VF gibt eine falsche Länge. |
| **LOSS** | Dämpfung in eine Richtung (die Hälfte der Rückflussdämpfung) bei 1,8 / 3,6 / 7,1 / 14 / 29 / 50 / 145 / 435 MHz; nach einer Längenmessung auch in dB pro 100 m |
| **Z0** | Wellenwiderstand: erst Ende **offen** messen, dann Ende **kurzgeschlossen** (Innenleiter auf Schirm). Z0 = √(Z offen · Z kurz) über viele Frequenzen, der Median; dazu „sieht aus wie ein 50-Ω-Kabel“. |
| **FAULT** | Fehlerort: wie stark es aus welcher Entfernung zurückkommt. **RANGE** 15 / 50 / 150 m (je kürzer, desto feiner). Das offene Ende ist die größte Spitze; Stecker, Knicke oder nasse Stellen davor zeigen sich als kleinere Spitzen. Mit 50-Ω-Abschluss am Ende sieht man nur die Fehler. Die Liste nennt die Spitzen der Reihe nach. |

Für genaue Werte vorher [kalibrieren](#15-kalibrieren), über den ganzen Bereich (FULL).

## 13. S21 – Durchgang messen

<img src="images/s21_no_thru.png" width="200"> <img src="images/s21_thru_ask.png" width="200"> <img src="images/s21_thru_done.png" width="200"> <img src="images/s21_filter.png" width="200">

EXTRA → **S21** misst, was von **Port 1 nach Port 2** durchkommt – für Filter, Dämpfungsglieder,
Verstärker oder Kabel. Neu seit 0.2.9.

1. **RANGE** wählt den Bereich: 1–30 MHz, 1–60 MHz, 50–200 MHz, 100–500 MHz, 400 MHz–1 GHz,
   50 kHz–1,5 GHz, 50 kHz–3 GHz.
2. **THRU:** Port 1 und Port 2 mit dem Kabel (oder Adapter) verbinden, mit dem später gemessen
   wird → MEASURE. Das wird 0 dB für diesen Bereich (gespeichert, auch nach dem Ausschalten).
   Ohne THRU steht unten „NO THRU FOR THIS RANGE“ und die Werte sind roh.
3. Optional **ISO** (Isolation): 50-Ω-Lasten an beide Ports → MEASURE. Zieht ab, was im Gerät
   selbst übersprecht – nur für sehr tiefe Sperrfilter nötig. Erst nach THRU.
4. Das Messobjekt zwischen Port 1 und Port 2 einsetzen.

Angezeigt werden die Kurve in dB, der **Marker** (antippen oder ◀ ▶), dort **S21** in dB und die
**Phase**, die **Spitze** (höchster Wert und Frequenz) und die **−3-dB-Bandbreite** um die Spitze.
**HOLD** (oder die mittlere Taste) hält die Messung an.

Über USB liefern jetzt `data 1` und `scan … 4` echte S21-Werte (z. B. für NanoVNA-Saver).
`s21test` gibt die Pegel von Referenz und Port 2 bei allen vier Empfänger-Verstärkungen aus,
`s21gain 0…3` stellt die Verstärkung ein (Standard 0; ein THRU gilt nur für die Verstärkung, mit
der er gemessen wurde).

## 14. ANTENNA CALCULATOR – Antennen berechnen

<img src="images/ant_dipole.png" width="200"> <img src="images/ant_invv.png" width="200"> <img src="images/ant_vertical.png" width="200"> <img src="images/ant_efhw.png" width="200">
<img src="images/ant_tune_ready.png" width="200"> <img src="images/ant_tune_result.png" width="200">

EXTRA → **ANTENNA** rechnet die Startlängen einfacher Drahtantennen aus und hilft danach beim
Abstimmen. Neu seit 0.4.6.

Oben wählt man das **Band** (antippen oder ◀ ▶ = nächstes Band, Bandmitte) oder tippt die
**Frequenz** ein. Der Schalter **WIRE** wählt blanken Draht (Faktor 0,95) oder isolierten Draht
(0,93, die Isolierung macht die Welle auf dem Draht etwas langsamer).

| Antenne | zeigt |
|---|---|
| **DIPOLE** | Gesamtlänge, Länge je Schenkel, Speiseimpedanz (50–75 Ω, je nach Höhe), halbe Wellenlänge in Luft |
| **INV-V** | Inverted V mit Öffnungswinkel 90° oder 120° (antippen): Gesamtlänge, je Schenkel, wie tief die Enden unter der Spitze hängen |
| **VERT** | λ/4-Vertikal: Strahler, 2–4 Radiale; Radiale 45° geneigt (etwa 50 Ω) oder flach (etwa 36 Ω) |
| **EFHW** | endgespeiste Halbwelle mit 49:1-Übertrager: Drahtlänge, Gegengewicht, auf welchen Bändern dieselbe Länge auch geht |

Die Formeln liefern einen **Startwert**. Höhe über Grund, Draht, Bäume und Dach verschieben die
Resonanz, deshalb lieber etwas länger abschneiden und dann mit **TUNE** abstimmen.

**TUNE** (oder **TUNE THIS ANTENNA**) übernimmt Antenne und Zielfrequenz:

1. Vorher kalibrieren (TOOLS → CALIB).
2. Die Antenne, gebaut mit den Längen aus dem Rechner, an Port 1 → **MEASURE**.
3. Das Gerät misst von −20 % bis +20 % um die Zielfrequenz und sucht das SWR-Minimum, also die
   tatsächliche Resonanz.
4. Es zeigt, um wie viel **jeder Schenkel** (Vertikal: der Strahler, EFHW: der Draht) gekürzt oder
   verlängert werden muss, in cm und in Prozent, dazu die SWR-Kurve mit Resonanz (rot) und Ziel
   (blau). Die Prozentangabe stimmt auch, wenn die Antenne anders lang gebaut wurde.
5. Lieber etwas weniger abschneiden, dann **MEASURE AGAIN**. Liegt die Resonanz weniger als 0,5 %
   neben dem Ziel, steht dort **OK**.

Findet das Gerät kein klares SWR-Minimum im Bereich (Verbindung prüfen, oder die Antenne liegt
weit daneben), steht dort „NO CLEAR SWR DIP“. Dann hilft FREE mit einem breiteren Bereich.

## 15. Kalibrieren

<img src="images/cal_start.png" width="200"> <img src="images/cal_after_open.png" width="200">

TOOLS → **CALIB**. Der Assistent führt durch **OPEN**, **SHORT** und **LOAD** (50 Ω) am Port 1:

1. Standard anschrauben, **OK · MEASURE** tippen (oder mittlere Taste). Die Messung dauert einige
   Sekunden, der Knopf zeigt den Fortschritt.
2. Der nächste Standard wird angezeigt. Über die Seitenleiste oder die Zeilen lässt sich jeder
   Schritt auch einzeln wiederholen.
3. Nach dem letzten Schritt **SAVE · FINISH**.

Ein Durchgang kalibriert **drei Bereiche auf einmal**: voll (50 kHz – 3 GHz), HF
(50 kHz – 60 MHz, feine Schritte für 160 m bis 6 m) und VHF/UHF (50 – 500 MHz). Jede Messung
verwendet automatisch den passendsten. THRU für Port 2 gehört zur [S21-Messung](#13-s21--durchgang-messen)
und wird dort gemacht.

Am besten direkt am Ende des Kabels kalibrieren, an dem später die Antenne hängt.

### Erinnerung: regelmäßig kalibrieren

<img src="images/calhint_starts.png" width="200"> <img src="images/calhint_temp.png" width="200">

Eine Kalibrierung gilt nicht ewig: **Temperatur**, ein **anderes Kabel oder ein Adapter** und
**abgenutzte Stecker** verschieben die Werte mit der Zeit. Deshalb erinnert EasyVNA TNG daran:

- **Ab dem 10. Start** seit der letzten Kalibrierung erscheint nach dem Boot-Screen
  „TIME TO CALIBRATE“. Ist das Gerät **noch gar nicht kalibriert**, kommt der Hinweis bei jedem
  Start.
- Wenn sich die **Temperatur** im Gerät seit der Kalibrierung um **10 °C oder mehr** geändert hat –
  z. B. drinnen kalibriert, draußen im Winter gemessen. Das prüft das Gerät im Hauptmenü alle
  30 Sekunden (ab 90 Sekunden nach dem Einschalten), der Hinweis kommt einmal pro Einschalten.
  Gemessen wird mit dem Temperaturfühler im Prozessor; der Wert zeigt die Änderung, nicht die
  Raumtemperatur.

**CALIBRATE NOW** startet den Kalibrier-Assistenten, **LATER** geht weiter wie gewohnt (der Hinweis
nach Starts kommt dann beim nächsten Start wieder). SETUP → INFO zeigt unter **CAL AGE**, wie viele
Starts die Kalibrierung alt ist und wie sich die Temperatur seither geändert hat.

## 16. Frequenz eingeben

<img src="images/keypad.png" width="200">

Zahl eintippen (mit Punkt für Nachkommastellen), dann die Einheit **KHZ** oder **MHZ** – damit
ist die Eingabe fertig. **DEL** löscht die letzte Ziffer, **BACK** bricht ab.
Erlaubt sind 50 kHz bis 3000 MHz.

## 17. SETUP

<img src="images/setup_call_page.png" width="200"> <img src="images/setup_iaru.png" width="200"> <img src="images/setup_screen.png" width="200"> <img src="images/setup_sound.png" width="200"> <img src="images/setup_boot.png" width="200">

| Knopf | Inhalt |
|---|---|
| **CALL** | Tastatur für das Rufzeichen; oben umschalten zwischen **HAM CALLSIGN** und **CB SKIP** (bei CB gibt es eine Leertaste statt „/“). Bis zu 10 Zeichen. **SAVE** speichert und zeigt den Boot-Screen zur Kontrolle. |
| **IARU** | IARU-Region 1, 2 oder 3 (Bandgrenzen in HAM) |
| **SCREEN** | Farbschema · **ROTATE 180°** (Bild und Touch drehen) · **TOUCH** (Touch neu kalibrieren, 3 Ziele) |
| **SOUND** | **START SOUND** (eigene kurze Fanfare beim Einschalten, ein/aus) · **SWR ALARM FROM** (ab welcher Stufe der Warnton kommt: 1,5 / 2,0 / 2,5 / 3,0) · **ALARM IN SINGLE / HAM / ASSIST** (Warnton je Mode ein/aus) |
| **INFO** | Version, Gerät, Display-ID, Akku, Kalibrierstatus, USB, Lizenzen · **RF CHECK** (Empfänger-Test, siehe unten) |
| **BOOT** | Splash ein/aus · Favorit (antippen löscht) · ASK AT START (Rufzeichen vergessen, beim nächsten Start neu fragen) |

**INFO** (SETUP → INFO, unterster Knopf der Seitenleiste): Version, Gerät, Display-ID, Akku, Kalibrierstatus, USB.

<img src="images/info.png" width="200">

### RF CHECK (Empfänger-Test)

<img src="images/info_rfcheck.png" width="200">

SETUP → INFO → **RF CHECK** prüft den Empfänger bei 3,6, 14,2, 50 und 145 MHz. Vorher eine
50-Ω-Dummyload an Port 1 schrauben. Die Tabelle zeigt:

| Spalte | Bedeutung | gutes Gerät (Rev.D) |
|---|---|---|
| **REF** | Stärke des Referenzsignals am ADC (Rohwert Spitze–Spitze, Vollausschlag 4095) | etwa 290–570 |
| **PORT** | was von der Dummyload zurückkommt | klein, etwa 15–70 |
| **NOISE** | wie stark 16 Messungen hintereinander streuen | 0,000–0,001 |
| **IF HZ** | wie weit die Zwischenfrequenz neben dem ADC-Takt liegt | fester Wert, z. B. −7, bei allen Frequenzen gleich |

Springen die Messwerte, hilft ein Foto dieser Tabelle bei der Fehlersuche.

## 18. Themes und Drehen

<img src="images/theme_dialog.png" width="200"> <img src="images/main_bw.png" width="200"> <img src="images/main_wb.png" width="200">

Drei Farbschemata: **LCARS COLOR**, **BLACK / WHITE** (weiß auf schwarz) und
**WHITE / BLACK** (schwarz auf weiß, gut im Sonnenlicht). Wählen über die Ecke THEME links unten,
oder SETUP → SCREEN.

<img src="images/rotate_dialog.png" width="200">

**Drehen:** SETUP → SCREEN → ROTATE 180°, oder die Ecke DISPLAY links oben → ROTATE. Bild und Touch stehen dann auf dem Kopf, links
und rechts der Tasten werden mitgetauscht – praktisch, wenn die Buchsen nach oben zeigen sollen.
Nochmals antippen dreht zurück.

## 19. USB

Am PC meldet sich EasyVNA TNG als serieller Port (VID/PID 0483:5740, wie jeder NanoVNA) mit
einer Befehlszeile im NanoVNA-Stil (Prompt `ch> `):

| Befehl | Wirkung |
|---|---|
| `info`, `version` | Firmware und Kalibrierstatus |
| `sweep start stop [punkte]` | Bereich für `data` / `frequencies` setzen |
| `data 0` / `data 1` | S11 / S21 als Real- und Imaginärteil (S21 mit THRU-Normierung, falls vorhanden) |
| `frequencies` | die Frequenzen des Bereichs |
| `scan start stop [punkte] [maske]` | messen und ausgeben (Maske 1 = Frequenz, 2 = S11, 4 = S21) |
| `pause`, `resume` | Messung am Gerät anhalten / weiter |
| `callsign [text]` | Rufzeichen lesen / setzen |
| `capture` | Bildschirm als 480 × 800 RGB565, Big Endian |
| `ecapb letztes y0 n` | Zeilen y0 … y0+n−1, jede mit Länge (die Web App prüft jede Zeile und fragt bei Fehlern nochmal) |
| `ecap [bild]` | Bildschirm gepackt, nur wenn sich etwas geändert hat (für die Web App) |
| `easy` | meldet `EasyVNA-TNG <version> 480 800` (so erkennt die Web App das Gerät) |
| `etap x y [ms]` | Tippen auf den Schirm (Fernbedienung) |
| `ekey left\|mid\|right\|long` | Taste drücken (`long` = mittlere Taste lang) |
| `s21test` | Pegel von Referenz und Port 2 bei 9 Frequenzen und 4 Verstärkungen |
| `s21gain [0…3]` | Empfänger-Verstärkung für Port 2 lesen / setzen |
| `lcdtest` | prüft, wie das Display Pixel zurückliefert (Fehlersuche Bildschirmkopie) |
| `touchcal`, `reset` | Touch-Kalibrierung / Neustart |

### Web App: Bildschirm am PC und Messen

Auf https://alpineradiowaves.github.io/EasyVNA/#app (Chrome oder Edge) unter **Device**
„EasyVNA TNG (NanoVNA-F V2)“ wählen (oder „Auto“) und **Connect** klicken:

- **Screen Mirror** zeigt den Bildschirm live (480 × 800). Klick = Tippen, gedrückt halten =
  halten (2 s = Favorit). Die Knöpfe ◀ / MIDDLE / ▶ / MIDDLE LONG sind die drei Tasten.
- **Measure** misst über USB (bis 2001 Punkte, in Stücken zu 101) und zeigt SWR, Smith, Z,
  Rückflussdämpfung; Speichern als S1P, S2P, CSV oder PNG.

Für die Bildschirmkopie liest die Firmware das Display zurück. Beim ersten Mal prüft sie mit vier
Pixeln links oben, wie das Display sie zurückgibt; der Schirm wird danach neu gezeichnet. Bleibt
das Bild in der Web App schwarz, bitte die Antwort auf `lcdtest` schicken.

Der USB-Teil ist der am wenigsten erprobte Teil dieser Version.

## 20. Fehlersuche

| Problem | Lösung |
|---|---|
| Kein Laufwerk beim Update | Ausschalten, mittlere Taste halten und erst dann einschalten; Taste halten, bis das Laufwerk erscheint |
| Speicherdialog lässt nicht aufs Laufwerk speichern | `update.bin` herunterladen und von Hand aufs Laufwerk kopieren |
| Touch trifft daneben | SETUP → SCREEN → TOUCH |
| „NO CAL“ unten | TOOLS → CALIB durchführen |
| Werte springen / unplausibel | neu kalibrieren, Stecker prüfen; SETUP → INFO → RF CHECK mit Dummyload, Foto an OE4JHW |
| Rote Meldung „RECEIVER …“ oder „CLOCK …“ beim Start | Foto an OE4JHW schicken; zurück zur Original-Firmware siehe [Kapitel 2](#2-installieren) |
| Bildschirm bleibt schwarz | zurück zur Original-Firmware (Kapitel 2) und Rückmeldung geben |

Rückmeldungen und Fotos bitte über GitHub oder YouTube an OE4JHW.
