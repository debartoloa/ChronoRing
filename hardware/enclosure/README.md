# 🖨️ ChronoRing — Case 3D (Enclosure)

Questa cartella raccoglie i contenitori 3D di **ChronoRing**, suddivisi per variante hardware affinché non vengano confusi tra loro:

---

## 📂 Struttura dei File per Variante Hardware

### 1. Versione con Display — Freenove ESP32-S3 Display 2.8" (`FNK0104B`)
Contenitore compatto su misura per **Freenove ESP32-S3 Display 2.8"**, con alloggiamento dedicato e passaggio/collegamento per il modulo relè connesso alla porta **UART a 4 pin** (`GPIO 44` / `RXD`).

| Cartella / File | Formato | Scopo | Link Diretto |
| :--- | :--- | :--- | :--- |
| **`stl/ChronoRing_BOX.stl`** | `.stl` | Modello pronto per lo slicing e la stampa 3D diretta (Display S3) | [`ChronoRing_BOX.stl`](./stl/ChronoRing_BOX.stl) |
| **`cad/ChronoRing_BOX.f3d`** | `.f3d` | Sorgente parametrico modificabile in **Autodesk Fusion 360** (Display S3) | [`ChronoRing_BOX.f3d`](./cad/ChronoRing_BOX.f3d) |

### 2. Versione Headless — ESP32 Classic (`ESP32-WROOM`, senza display)
Contenitore dedicato alla scheda **ESP32 Classic DevKit / WROOM-32** per installazioni headless (controllo tramite Web UI / mDNS `chronoring.local`).

| Cartella / File | Formato | Scopo | Link Diretto |
| :--- | :--- | :--- | :--- |
| **`stl/ChronoRing_ESP32_Classic_Headless.3mf`** | `.3mf` | Progetto 3MF pronto per lo slicing (ESP32 Classic Headless, `esp32-wroom-box`) | [`ChronoRing_ESP32_Classic_Headless.3mf`](./stl/ChronoRing_ESP32_Classic_Headless.3mf) |
| **`stl/ChronoRing_ESP32_Classic_Headless.stl`** | `.stl` | Mesh STL pronta per lo slicing universale (ESP32 Classic Headless, `esp32-wroom-box`) | [`ChronoRing_ESP32_Classic_Headless.stl`](./stl/ChronoRing_ESP32_Classic_Headless.stl) |

---

## ⚙️ Parametri di Stampa 3D Testati

I parametri seguenti sono stati testati sul campo per garantire resistenza meccanica, tolleranze precise su display/connettori e durabilità in ambiente scolastico:

| Parametro | Valore Testato | Note |
| :--- | :--- | :--- |
| **Slicer** | **Anycubic Slicer** | Profilo standard per il materiale |
| **Filamento** | **eSUN PETG Basic** | Resistente al calore e agli urti rispetto al PLA standard |
| **Pareti / Perimetri** | **5 perimetri** | Consigliato per maggiore robustezza strutturale delle pareti e dei punti di fissaggio |
| **Altri parametri** | **Standard profilo PETG** | Altezza layer, riempimento, temperature e velocità predefinite del profilo PETG |

---

## 🛠️ Come Usare i File

### 1. Stampa Diretta (`.stl`)
1. Apri [`stl/ChronoRing_BOX.stl`](./stl/ChronoRing_BOX.stl) in **Anycubic Slicer** (o nello slicer compatibile della tua stampante, es. PrusaSlicer, OrcaSlicer, Bambu Studio).
2. Seleziona il profilo standard **PETG** (consigliato **eSUN PETG Basic**).
3. Imposta **5 perimetri / pareti**.
4. Esegui lo slicing mantenendo gli altri parametri standard del profilo PETG e avvia la stampa.

### 2. Modifica Parametrica in Autodesk Fusion 360 (`.f3d`)
1. Apri [`cad/ChronoRing_BOX.f3d`](./cad/ChronoRing_BOX.f3d) in **Autodesk Fusion 360** (*File → Apri → Seleziona dal computer*).
2. Adatta eventuali fori di fissaggio a parete, aperture per cavi/pressacavi UART o tolleranze in base al tuo modulo relè.
3. Esporta il risultato aggiornato come **`.stl` / `.3mf`** in `hardware/enclosure/stl/` per la stampa (ed eventualmente come **`.step`** in `hardware/enclosure/cad/`).
