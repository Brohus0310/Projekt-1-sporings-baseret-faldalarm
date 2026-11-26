"""Beregninger til piezoens maalejournal. Koer foer lav_piezo_grafer.py."""
from pathlib import Path
import csv
import json
import numpy as np

MAPPE = Path(__file__).resolve().parents[1]
RAADATA = MAPPE / 'raadata'
RESULTATER = MAPPE / 'data'
R_TEST = 1000.0


def laes_data(nummer, alle_kolonner=False):
    data = np.genfromtxt(
        RAADATA / f'scope_{nummer}.csv', delimiter=',', skip_header=2
    )
    kontrol = data if alle_kolonner else data[:, :3]
    return data[np.isfinite(kontrol).all(axis=1)]


def tilpas_sinus(tid, spaending, frekvens):
    # Modellen er d + a*cos(2*pi*f*t) + b*sin(2*pi*f*t).
    model = np.column_stack([
        np.ones_like(tid),
        np.cos(2 * np.pi * frekvens * tid),
        np.sin(2 * np.pi * frekvens * tid),
    ])
    d, a, b = np.linalg.lstsq(model, spaending, rcond=None)[0]
    kurve = model @ np.array([d, a, b])
    fejl = float(np.sqrt(np.mean((spaending - kurve) ** 2)))

    # a - j*b indeholder sinuskurvens amplitude og fase.
    kompleks_amplitude = complex(a, -b)
    return kompleks_amplitude, fejl, kurve


def find_frekvens(tid, spaending, forventet=None):
    # Frekvensen findes ved at soege efter den bedst passende sinuskurve.
    if forventet is not None:
        nedre, oevre = forventet * 0.98, forventet * 1.02
        gentagelser = 50
    else:
        # Til den foerste maaleserie findes et startbud med FFT.
        dt = np.median(np.diff(tid))
        spektrum = abs(np.fft.rfft(spaending - spaending.mean()))
        spektrum[0] = 0
        frekvenser = np.fft.rfftfreq(len(tid), dt)
        start = frekvenser[np.argmax(spektrum)]
        bredde = 1 / (tid[-1] - tid[0])
        punkter = np.linspace(max(1, start - bredde), start + bredde, 101)
        fejl = [tilpas_sinus(tid, spaending, f)[1] for f in punkter]
        indeks = np.argmin(fejl)
        nedre = punkter[max(0, indeks - 1)]
        oevre = punkter[min(len(punkter) - 1, indeks + 1)]
        gentagelser = 45

    forhold = (np.sqrt(5) - 1) / 2
    for _ in range(gentagelser):
        f1 = oevre - forhold * (oevre - nedre)
        f2 = nedre + forhold * (oevre - nedre)
        if tilpas_sinus(tid, spaending, f1)[1] < tilpas_sinus(tid, spaending, f2)[1]:
            oevre = f2
        else:
            nedre = f1
    return (nedre + oevre) / 2


def beregn_sinus(nummer, forventet=None):
    data = laes_data(nummer, alle_kolonner=forventet is not None)
    tid, ch1, ch2 = data[:, 0], data[:, 1], data[:, 2]
    f = find_frekvens(tid, ch2, forventet)
    vr, fejl1, _ = tilpas_sinus(tid, ch1, f)
    vin, fejl2, _ = tilpas_sinus(tid, ch2, f)

    # Sinusopstilling: CH1 over testmodstanden, CH2 over hele serien.
    vp = vin - vr
    stroem = vr / R_TEST
    z = vp / stroem

    # np.angle finder vinklen for et komplekst tal, her i grader.
    fase_i = float(np.angle(stroem, deg=True))
    fase_vp = float(np.angle(vp, deg=True))
    fase_z = float(np.angle(z, deg=True))
    faseforspring = -fase_z
    tidsforspring = faseforspring / (360 * f)

    return {
        'file': f'scope_{nummer}',
        'frequency_Hz': float(f),
        'VR_pp_V': float(2 * abs(vr)),
        'VP_pp_V': float(2 * abs(vp)),
        'I_pp_mA': float(2 * abs(stroem) * 1000),
        'Zabs_ohm': float(abs(z)),
        'phase_deg': fase_z,
        'Rseries_ohm': float(z.real),
        'Xseries_ohm': float(z.imag),
        'Cseries_nF': float(-1 / (2 * np.pi * f * z.imag) * 1e9),
        'Cparallel_nF': float((1 / z).imag / (2 * np.pi * f) * 1e9),
        'CH1_residual_rms_V': fejl1,
        'CH2_residual_rms_V': fejl2,
        'current_phase_deg': fase_i,
        'piezo_voltage_phase_deg': fase_vp,
        'current_lead_deg': faseforspring,
        'time_lead_us': float(tidsforspring * 1e6),
    }


def gem_json(navn, indhold):
    (RESULTATER / navn).write_text(
        json.dumps(indhold, indent=2, ensure_ascii=False), encoding='utf-8'
    )


def gem_csv(navn, raekker):
    with (RESULTATER / navn).open('w', newline='', encoding='utf-8-sig') as fil:
        writer = csv.DictWriter(fil, fieldnames=list(raekker[0]))
        writer.writeheader()
        writer.writerows(raekker)


def beregn_restspaending():
    # Afladningsopstilling: piezovolt = CH1 - CH2.
    data18 = laes_data(18, alle_kolonner=True)
    tid18 = data18[:, 0] * 1e6
    vp18 = data18[:, 1] - data18[:, 2]
    referencer = []

    # Slukketidspunkterne er udpeget paa den gemte maaling.
    for start in [-136.25, 113.5]:
        vindue = (tid18 >= start - 5) & (tid18 <= start - 1)
        referencer.append(float(vp18[vindue].mean()))
    v0 = float(np.mean(referencer))

    data19 = laes_data(19, alle_kolonner=True)
    tid19 = data19[:, 0] * 1e6
    vp19 = data19[:, 1] - data19[:, 2]
    vinduer = []

    # Indkoblingstidspunkterne er ogsaa udpeget paa maalegrafen.
    for nummer, indkobling in enumerate([-262.0, -12.0, 238.0, 488.0], 1):
        vindue = (tid19 >= indkobling - 3) & (tid19 <= indkobling - 0.5)
        v = vp19[vindue]
        vinduer.append({
            'period': nummer,
            'window_start_us': indkobling - 3,
            'window_end_us': indkobling - 0.5,
            'N': int(vindue.sum()),
            'CH1_mean_V': float(data19[vindue, 1].mean()),
            'CH2_mean_V': float(data19[vindue, 2].mean()),
            'rest_signed_mean_V': float(v.mean()),
            'rest_abs_mean_V': float(abs(v).mean()),
            'rest_max_abs_V': float(abs(v).max()),
            'sample_std_V': float(v.std()),
            'math_mean_V': float(data19[vindue, 3].mean()),
            'max_abs_percent_V0': float(abs(v).max() / v0 * 100),
        })

    # Perioden er bestemt mellem to udpegede haendelser i scope_17.
    periode = 113.5 - (-136.5)
    slukketid = -11.5 - (-136.5)
    resultat = {
        'V0_reference_from_scope18_V': v0,
        'period_us': periode,
        'frequency_Hz': 1e6 / periode,
        'off_time_us': slukketid,
        'windows': vinduer,
    }
    gem_json('scope_19_resultater.json', resultat)
    gem_csv('scope_19_beregning_resultater.csv', vinduer)
    return resultat


def main():
    RESULTATER.mkdir(parents=True, exist_ok=True)
    kontroller = [
        beregn_sinus(n, 1000 if n < 23 else 4000)
        for n in range(20, 24)
    ]
    kapacitanser = np.array([r['Cseries_nF'] for r in kontroller[:3]])
    gem_json('scope_20_23_resultater.json', {
        'records': kontroller,
        'Cseries_1kHz_mean_nF': float(kapacitanser.mean()),
        'Cseries_1kHz_sample_std_nF': float(kapacitanser.std(ddof=1)),
        'Cseries_1kHz_range_percent_of_mean': float(
            np.ptp(kapacitanser) / kapacitanser.mean() * 100
        ),
    })
    gem_csv('scope_20_23_resultater.csv', kontroller)

    foerste_serie = []
    for n in range(3, 15):
        r = beregn_sinus(n)
        foerste_serie.append({
            'file': r['file'], 'f_Hz': r['frequency_Hz'],
            'VR_pp_sine_V': r['VR_pp_V'], 'VP_pp_sine_V': r['VP_pp_V'],
            'I_pp_mA': r['I_pp_mA'], 'R_ohm': r['Rseries_ohm'],
            'X_ohm': r['Xseries_ohm'], 'Zabs_ohm': r['Zabs_ohm'],
            'phase_deg': r['phase_deg'], 'Cs_nF': r['Cseries_nF'],
        })
    gem_json('sinus_resultater_foreloebige.json', foerste_serie)
    gem_csv('sinus_resultater_foreloebige.csv', foerste_serie)
    rest = beregn_restspaending()

    for r in kontroller:
        print(f"{r['file']}: f={r['frequency_Hz']:.3f} Hz, "
              f"faseforspring={r['current_lead_deg']:.2f} grader, "
              f"tidsforspring={r['time_lead_us']:.2f} us")
    print(f"Startspaending: {rest['V0_reference_from_scope18_V']:.6f} V")
    print('Resultaterne er gemt i mappen data.')


if __name__ == '__main__':
    main()
