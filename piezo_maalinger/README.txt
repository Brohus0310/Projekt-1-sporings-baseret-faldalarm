PYTHON-PROGRAMMER TIL TEST AF PASSIV PIEZOENHED

INDHOLD
kode/beregn_piezo.py beregner faseforskydning, kompleks impedans,
kapacitans, startspænding og restspænding fra oscilloskopets CSV-filer.
kode/lav_piezo_grafer.py laver 24 figurer, herunder sinuskurver,
bodeplots og afladningsgrafer. Figurerne gemmes som PNG og SVG.
raadata indeholder de oprindelige CSV- og TXT-eksporter fra oscilloskopet.
requirements.txt angiver de nødvendige Python-pakker.

SÅDAN KØRES KODEN
Python skal være installeret. Åbn en terminal i mappen piezo_maalinger,
så requirements.txt er i den aktuelle mappe. Kør i denne rækkefølge:

python -m pip install -r requirements.txt
python kode/beregn_piezo.py
python kode/lav_piezo_grafer.py

På Windows kan python erstattes med py, hvis det er navnet på installationen.
Beregningerne gemmes automatisk i data, og figurerne gemmes i figurer.
Mapperne oprettes af programmerne. Behold kode og raadata ved siden af hinanden.

OM MÅLINGERNE
Testmodstanden ved sinusmålingerne er 1 kOhm.
CH1 måler over testmodstanden, og CH2 måler over hele serieforbindelsen.
Piezospændingen beregnes som CH2 minus CH1, og strømmen som CH1 / 1000 ohm.
Fasen beregnes ved tilpasning af sinuskurverne; den er ikke antaget på forhånd.
Kontrolmålingerne scope_20 til scope_22 er ved ca. 1 kHz,
og scope_23 er ved ca. 4 kHz. Den tidligere frekvensserie behandles separat.
Bodeplottets sammenhængende modelkurve skal skelnes fra de målte punkter.

Ved afladningsmålingen er forsyningen 12 V og parallelmodstanden 226 ohm.
Her beregnes piezospændingen som CH1 minus CH2.
Startspændingen bestemmes fra scope_18 og restspændingen fra scope_19,
under forudsætning af samme opstilling og forsyningsindstilling.
Kun slutningen af afladningen i scope_19 anvendes, fordi CH2 er afskåret
i begyndelsen. De anvendte tidsvinduer er valgt på målekurverne og angivet
i beregningsprogrammet; programmet finder dem ikke automatisk.

Koden er den samme som i målejournalens kodebilag.
