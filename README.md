 


DOIO kb16b-02 V2 .json KB16-01

## 🚀 Quick Start

### Windows Users (Pre-built Binary)

1. **Download** the latest release from [Releases](#) page
2. **Extract** all files to a folder (keep `map.exe` alongside `DOIOEditor.exe`)
3. **Run** `DOIOEditor.exe`
4. **Load** your `design.json` (File → Open Design)
5. **Load or create** a keymap (File → Open Config)
6. **Start editing!**

### What You Need

| Item | Description | Where to Get |
|------|-------------|--------------|
| `design.json` | Keyboard layout definition | Download from DOIO or create yourself |
| `me.json` | Keymap configuration | Created/edited by the editor |
| `map.exe` | Flash utility | Built from `map.py` (included) |

### First-Time Setup

1. **Get your keyboard's design.json**
   - Check DOIO's official repository
   - Or use the example in `examples/` folder
   - Must match your exact keyboard model

2. **Create a new keymap**
   - File → Open Config (choose existing or create new)
   - Editor creates default configuration with KC_TRNS for physical keys

3. **Test your setup**
   - Click a key to select it
   - Pick a keycode from the picker
   - See the label update on the keyboard visualization

4. **Flash to keyboard**
   - Save your config (Ctrl+S)
   - File → Flash to Keyboard (Ctrl+Shift+S)
   - Confirm the operation

Preview editor
 <img width="1164" height="710" alt="11" src="https://github.com/user-attachments/assets/ab2805ef-ac2c-41a0-9a4a-db32ae9023d4" />



test working 
<img width="1000" height="450" alt="1776947733886" src="https://github.com/user-attachments/assets/ba0f86a5-d285-4792-b108-a1c55ca763b6" />
<img width="1000" height="450" alt="1776947733913" src="https://github.com/user-attachments/assets/a4bae8e6-8fd8-40eb-b979-9c61ddc5fc55" />

## 🛠️ Building from Source

### System Requirements

| Component | Requirement |
|-----------|-------------|
| **OS** | Windows 10/11 (64-bit) |
| **Compiler** | Visual Studio 2022 (C++17) |
| **Python** | 3.8 or later |
| **RAM** | 4GB minimum (8GB recommended) |
| **Disk** | 500MB free space |

### Dependencies

#### C++ Libraries (included or system)
- **Dear ImGui** (v1.90+ with docking branch)
- **DirectX 11** (Windows SDK)
- **nlohmann/json** (header-only)

#### Python Packages (for map.exe)
```bash
pip install hidapi qmk-via pyinstaller

Step-by-Step Build
1. Clone Repository
bash
git clone https://github.com/yourusername/doio-keyboard-editor.git
cd doio-keyboard-editor
2. Setup Submodules (if any)
bash
git submodule update --init --recursive
3. Install Python Dependencies
bash
pip install -r requirements.txt
Or manually:

bash
pip install hidapi qmk-via
4. Open Visual Studio Solution
Open DOIOEditor.sln in Visual Studio 2022

Ensure platform is set to x64 (not x86)

Select configuration: Release for distribution, Debug for development

5. Build the Project
Via Visual Studio:

Build → Build Solution (Ctrl+Shift+B)

Via Command Line:

bash
msbuild DOIOEditor.sln /p:Configuration=Release /p:Platform=x64 /m
6. Build map.exe
bash
pyinstaller --onefile --console --name map.exe --hidden-import=hid --hidden-import=qmk_via_api map.py
7. Run
Copy DOIOEditor.exe and map.exe to the same folder

Run DOIOEditor.exe



Project Structure
text
doio-keyboard-editor/
├── DOIOEditor.sln          # Visual Studio solution
├── Doio.cpp                # Main entry point, ImGui setup
├── Doio.h                  # Main header
├── KeyboardEditor.cpp      # Core editor logic
├── KeyboardEditor.h        # Editor declarations
├── KeyboardConfig.cpp      # JSON loading/saving
├── KeyboardConfig.h        # Config structures
├── KeycodeDefs.h           # Keycode database
├── Keytest.cpp             # Key tester implementation
├── Keytest.h               # Key tester header
├── LedScheme.h             # LED configuration
├── MacroLibrary.h          # Predefined macros (200+)
├── SessionState.h          # Session persistence
├── font.cpp                # Font loading
├── Resource.h              # Windows resources
├── map.py                  # Flash utility (Python)
├── examples/               # Example design.json files
│   ├── kb16-01.json
│   ├── kb16b-02.json
│   └── kb64g-01.json
└── README.md               # This file



 DOIO Keyboard Design Files Reference
Here's a complete list of all DOIO keyboard design files found in your repository, formatted for GitHub markdown:

Complete DOIO Keyboard Design Files List
#	Model	VID	PID	Matrix (Rows×Cols)	Keys	Lighting	File
1	KB01-X	0xFEED	0x6060	2×2	4	qmk_rgblight	KB01-X.json
2	KB03-01 v2	0xD010	0x0301	2×6	12	qmk_rgb_matrix	KB03-01 v2.json
3	kb03-01	0xFEED	0x6060	4×8	32	qmk_rgblight	kb03-01.json
4	KB03-03	0xD010	0x0303	3×4	12	qmk_rgb_matrix	KB03-03.json
5	KB03-04	0xD010	0x0304	3×5	15	qmk_rgb_matrix	KB03-04.json
6	kb03b-01	0xFEED	0x6060	2×5	10	qmk_rgblight	kb03b-01.json
7	kb3X-01	0xD010	0x0001	4×6	24	qmk_rgb_matrix	kb3X-01.json
8	kb3X-02	0xD010	0x0001	4×6	24	qmk_rgb_matrix	kb3X-02.json
9	KB04-02	0xD010	0x0402	2×5	10	qmk_rgb_matrix	KB04-02.json
10	KB04-B01	0xFEED	0x6060	4×6	24	qmk_rgblight	KB04-B01.json
11	KB05-01	0xFEED	0x6060	2×3	6	qmk_rgblight	KB05-01.json
12	KB08-01	0xD010	0x0801	4×4	16	qmk_rgb_matrix	KB08-01.json
13	kb09-01	0xFEED	0x6060	4×8	32	qmk_rgblight	kb09-01.json
14	kb12-01	0xFEED	0x6060	3×5	15	qmk_rgblight	kb12-01.json
15	KB12-02	0xD010	0x1202	4×5	20	qmk_rgb_matrix	KB12-02.json
16	KB16-01	0xFEED	0x6060	4×8	32	none	KB16-01.json
17	kb16b-02 V2	0xFEED	0x6060	5×7	35	none	kb16b-02 V2.json
18	KB17-01	0xFEED	0x6060	6×4	24	none	KB17-01.json
19	kb17b-01	0xFEED	0x6060	8×5	40	qmk_rgblight	kb17b-01.json
20	KB18-01	0xD010	0x1801	5×9	45	qmk_rgb_matrix	KB18-01.json
21	KB19-01	0xD010	0x1901	5×5	25	qmk_rgb_matrix	KB19-01.json
22	kb19b-01	0xFEED	0x6060	5×6	30	qmk_rgblight	kb19b-01.json
23	kb24b-01	0xFEED	0x6060	7×7	49	qmk_rgblight	kb24b-01.json
24	kb28g-01	0xD010	0x2801	6×9	54	qmk_rgb_matrix	kb28g-01.json
25	kb29by-01	0xFEED	0x6060	7×7	49	qmk_rgblight	kb29by-01.json
26	kb29bz-01	0xFEED	0x6060	7×7	49	qmk_rgblight	kb29bz-01.json
27	KB30-01	0xFEED	0x6060	6×7	42	none	KB30-01.json
28	KB64-0102 | 0xFEED | 0x6060 | 5×14 | 70 | qmk_rgblight | KB64-0102.json						
29	kb64g-01	0xD020	0x6402	10×9	90	qmk_rgb_matrix	kb64g-01.json
30	kb66b-01	0xFEED	0x6060	5×16	80	qmk_rgblight	kb66b-01.json
31	KB67-01	0xD010	0x6701	5×15	75	-	KB67-01.json
32	KB75-01	0xFEED	0x6060	6×15	90	qmk_rgblight	KB75-01.json
33	KB82-01	0xD010	0x8201	6×15	90	qmk_rgb_matrix	KB82-01.json
34	kb83	0xFEED	0x6060	5×17	85	qmk_rgblight	kb83.json
35	kb87	0xFEED	0x6060	6×16	96	qmk_rgblight	kb87.json
36	KB-87Labyrinth plate	0xFEED	0x6060	6×16	96	qmk_rgblight	KB-87Labyrinth plate.json
37	KB88-01	0xFEED	0x6060	9×10	90	none	KB88-01.json
38	KBGM-H10	0xD010	0x2401	5×8	40	qmk_rgb_matrix	KBGM-H10.json
39	KBGM-M02	0xD010	0xF201	3×10	30	qmk_rgb_matrix	KBGM-M02.json
40	KBGM-M03A-HE	0xD010	0x0311	4×20	80	qmk_rgb_matrix	KBGM-M03A-HE.json
41	KBGM-M03B-HE	0xD010	0x0312	4×20	80	qmk_rgb_matrix	KBGM-M03B-HE.json
Keyboard Series Classification
🔢 Numeric Series (KB##)
Series	Models	Description
KB01	KB01-X	Ultra-compact 2×2 (4 keys)
KB03	KB03-01, KB03-01 v2, KB03-03, KB03-04, kb03b-01	Compact macro pads (10-32 keys)
KB04	KB04-02, KB04-B01	Small form factor (10-24 keys)
KB05	KB05-01	Ultra-mini (6 keys)
KB08	KB08-01	4×4 matrix (16 keys)
KB09	kb09-01	4×8 matrix (32 keys)
KB12	kb12-01, KB12-02	Medium pads (15-20 keys)
KB16	KB16-01, kb16b-02 V2	4×8 and 5×7 layouts
KB17	KB17-01, kb17b-01	Vertical layouts (24-40 keys)
KB18	KB18-01	5×9 matrix (45 keys)
KB19	KB19-01, kb19b-01	Compact with encoder (25-30 keys)
KB24	kb24b-01	7×7 matrix (49 keys)
KB28	kb28g-01	6×9 matrix (54 keys)
KB29	kb29by-01, kb29bz-01	Symmetrical 7×7 (49 keys)
KB30	KB30-01	6×7 matrix (42 keys)
KB64	KB64-01`02, kb64g-01 | Large format (70-90 keys) |	
KB66	kb66b-01	5×16 matrix (80 keys)
KB67	KB67-01	5×15 matrix (75 keys)
KB75	KB75-01	6×15 matrix (90 keys)
KB82	KB82-01	6×15 matrix (90 keys)
KB83	kb83	5×17 matrix (85 keys)
KB87	kb87, KB-87Labyrinth plate	6×16 matrix (96 keys)
KB88	KB88-01	9×10 matrix (90 keys)
🎮 KBGM Series (Gaming/Macropads)
Model	Matrix	Keys	Features
KBGM-H10	5×8	40	H-shaped layout
KBGM-M02	3×10	30	Compact macropad
KBGM-M03A-HE	4×20	80	Hall Effect switches
KBGM-M03B-HE	4×20	80	Hall Effect variant
📐 3X Series (Ergonomic)
Model	Matrix	Keys	Description
kb3X-01	4×6	24	Split ergonomic layout
kb3X-02	4×6	24	Split ergonomic variant
Lighting Support
Lighting Type	Count	Models
qmk_rgb_matrix	14	KB03-01 v2, KB03-03, KB03-04, KB08-01, KB12-02, KB18-01, KB19-01, KB28g-01, KB64G-01, KB67-01, KB82-01, KBGM-H10, KBGM-M02, KBGM-M03A-HE, KBGM-M03B-HE, kb3X-01, kb3X-02
qmk_rgblight	16	KB01-X, KB03-01, KB04-B01, KB05-01, KB09-01, KB12-01, KB17b-01, KB19b-01, KB24b-01, KB29by-01, KB29bz-01, KB64-01`02, KB66b-01, KB75-01, KB83, KB87, KB-87Labyrinth plate |
none	5	KB16-01, KB16b-02 V2, KB17-01, KB30-01, KB88-01
Key Features by Model
Encoder Support
Models with encoder support (noted by e0, e1, etc. in matrix positions):

KB03-01 v2

KB08-01

KB12-02

KB18-01

KB19-01

KB64G-01

kb3X-01

kb3X-02

KBGM-M02

Hall Effect (HE) Models
KBGM-M03A-HE

KBGM-M03B-HE

Split/Ergonomic Layouts
kb3X-01

kb3X-02

KB-87Labyrinth plate

Full-Size Keyboards (80+ keys)
KB64-01`02 (70 keys)

kb64g-01 (90 keys)

kb66b-01 (80 keys)

KB75-01 (90 keys)

KB82-01 (90 keys)

kb83 (85 keys)

kb87 (96 keys)

KB-87Labyrinth plate (96 keys)

KB88-01 (90 keys)

USB VID/PID Reference
Vendor ID	Product ID	Models
0xD010	0x0001	kb3X-01, kb3X-02
0xD010	0x0301	KB03-01 v2
0xD010	0x0303	KB03-03
0xD010	0x0304	KB03-04
0xD010	0x0311	KBGM-M03A-HE
0xD010	0x0312	KBGM-M03B-HE
0xD010	0x0402	KB04-02
0xD010	0x0801	KB08-01
0xD010	0x1202	KB12-02
0xD010	0x1801	KB18-01
0xD010	0x1901	KB19-01
0xD010	0x2401	KBGM-H10
0xD010	0x2801	kb28g-01
0xD010	0x6701	KB67-01
0xD010	0x8201	KB82-01
0xD010	0xF201	KBGM-M02
0xD020	0x6402	kb64g-01
0xFEED	0x6060	All other models
 




