"""Grafer fra piezoens CSV-data og beregnede resultater.
Koer foerst beregn_piezo.py. Figurerne gemmes som PNG og SVG.
"""
from pathlib import Path
import csv
import json
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Arc, Circle

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'data'
RAW = ROOT / 'raadata'
OUT = ROOT
(OUT / 'figurer').mkdir(parents=True, exist_ok=True)
plt.rcParams.update({'font.family':'DejaVu Sans','font.size':10,'axes.titlesize':12,
                     'axes.labelsize':10,'legend.fontsize':9,'svg.fonttype':'none',
                     'axes.spines.top':False,'axes.spines.right':False,'savefig.facecolor':'white'})
COL={'r':'#a16a00','in':'#087e51','p':'#7852a2','model':'#cc5b22','grey':'#7d858c'}
records=json.loads((SRC/'scope_20_23_resultater.json').read_text(encoding='utf-8'))['records']
OLD=json.loads((SRC/'sinus_resultater_foreloebige.json').read_text(encoding='utf-8'))
REST=json.loads((SRC/'scope_19_resultater.json').read_text(encoding='utf-8'))
V0=REST['V0_reference_from_scope18_V']; RTEST=1000.
rs=records[-1]['Rseries_ohm']; cs=records[-1]['Cseries_nF']*1e-9
catalog=[]

def load(n):
    a=np.genfromtxt(RAW/f'scope_{n}.csv',delimiter=',',skip_header=2)
    return a[np.isfinite(a[:,:3]).all(axis=1)]

def fit(t,y,f):
    M=np.c_[np.ones(len(t)),np.cos(2*np.pi*f*t),np.sin(2*np.pi*f*t)]
    b=np.linalg.lstsq(M,y,rcond=None)[0]
    return M@b,complex(b[1],-b[2])

def style(ax,x,y):
    ax.set_xlabel(x);ax.set_ylabel(y);ax.grid(which='both',alpha=.22)

def save(fig,name,title,sources,caption,recommended=False,note=''):
    fig.savefig(OUT/'figurer'/f'{name}.png',dpi=300,bbox_inches='tight')
    fig.savefig(OUT/'figurer'/f'{name}.svg',bbox_inches='tight')
    plt.close(fig)
    catalog.append(dict(fil=name,titel=title,kildefiler=sources,billedtekst=caption,
                        anbefalet=recommended,bemaerkning=note))

def series_csv(name,headers,rows):
    with (OUT/'data'/f'{name}.csv').open('w',newline='',encoding='utf-8-sig') as f:
        w=csv.writer(f);w.writerow(headers);w.writerows(rows)

# 01: circuit arrangement, using a physical piezo block rather than assuming a capacitor.
fig,ax=plt.subplots(figsize=(9,4.6));ax.set_xlim(0,10);ax.set_ylim(0,5);ax.axis('off')
def wire(points):ax.plot(*zip(*points),color='#20252a',lw=1.7)
ax.add_patch(Rectangle((.45,1.6),1.5,1.6,fill=False,lw=1.5))
ax.text(1.2,2.4,'Gen Out\nsinus',ha='center',va='center')
wire([(1.95,2.8),(3,2.8)])
ax.add_patch(Rectangle((3,2.4),1.9,.8,facecolor='#f0eaf7',edgecolor=COL['p'],lw=1.5))
ax.text(3.95,2.8,'Passiv piezo',ha='center',va='center')
wire([(4.9,2.8),(6.5,2.8)])
ax.add_patch(Rectangle((6.5,2.5),1.4,.6,fill=False,lw=1.5))
ax.text(7.2,3.25,r'$R_{\mathrm{test}}=1\,\mathrm{k}\Omega$',ha='center')
wire([(7.9,2.8),(8.8,2.8),(8.8,1),(1.2,1),(1.2,1.6)])
for x,label,color in [(2.5,'CH2 (grøn)',COL['in']),(5.7,'CH1 (gul)',COL['r'])]:
    ax.plot(x,2.8,'o',color=color,ms=6)
    ax.annotate(label,xy=(x,2.85),xytext=(x,4.05),ha='center',color=color,
                arrowprops=dict(arrowstyle='->',color=color,lw=1.3))
for dx,y in [(.28,.8),(.19,.67),(.09,.54)]:wire([(8.8-dx,y),(8.8+dx,y)])
wire([(8.8,1),(8.8,.8)])
ax.text(7.1,.35,'Begge probers jordklemmer til fælles GND',ha='center',fontsize=9)
ax.text(1.8,1.22,'Generatorens jord',fontsize=9)
ax.text(5,4.65,'Opstilling til sinusmåling',ha='center',fontsize=13)
ax.text(4.5,.04,r'$v_P=\mathrm{CH2}-\mathrm{CH1},\qquad i=\mathrm{CH1}/R_{\mathrm{test}}$',ha='center')
save(fig,'01_sinus_opstilling','Opstilling til sinusmåling','Aftalt forsøgsopstilling',
     r'Opstilling til bestemmelse af piezoenhedens impedans. CH1 måler over testmodstanden, og CH2 måler over hele serieforbindelsen. Piezospændingen beregnes som CH2 minus CH1. Begge probers jordklemmer er forbundet til fælles GND.',True)

# 02-05: every sine scope file mentioned in the revised report.
for k,r in enumerate(records,2):
    n=int(r['file'].split('_')[1]);a=load(n);t=a[:,0];f=r['frequency_Hz'];vp=a[:,2]-a[:,1]
    fp,_=fit(t,vp,f);m=(t>=0)&(t<=min(t.max(),2/f))
    fig,axs=plt.subplots(2,1,sharex=True,figsize=(8,5.7),gridspec_kw={'height_ratios':[1,1]})
    axs[0].plot(t[m]*1e3,a[m,1],color=COL['r'],lw=.85,label='CH1: testmodstand')
    axs[0].plot(t[m]*1e3,a[m,2],color=COL['in'],lw=.85,label='CH2: samlet indgang')
    axs[0].legend(loc='upper right');style(axs[0],'','Spænding [V]')
    axs[1].plot(t[m]*1e3,vp[m],color=COL['p'],lw=.8,label='Piezo: rå CH2 − CH1')
    axs[1].plot(t[m]*1e3,fp[m],color='#20252a',ls='--',lw=1.2,label='Sinustilpasning inkl. DC-led')
    axs[1].legend(loc='upper right');style(axs[1],'Tid [ms]','Piezospænding [V]')
    fig.suptitle(f'{r["file"]}: sinusmåling ved {f:.1f} Hz',fontsize=13)
    fig.tight_layout(rect=(0,0,1,.96))
    name=f'{k:02d}_{r["file"]}_sinus'
    save(fig,name,f'{r["file"]}: sinusmåling',f'{r["file"]}.csv og .txt',
         r'Sinusmåling fra \texttt{'+r['file'].replace('_',r'\_')+r'}. Øverst vises de rå kanalspændinger. Nederst vises piezospændingen beregnet som CH2 minus CH1 samt en sinustilpasning til denne spænding. Der vises op til to perioder.',True,
         'Eksporteret Math er CH1−CH2. Fortegnet er rettet ved at beregne CH2−CH1 fra rådata.')
    series_csv(name,['tid_s','CH1_V','CH2_V','piezo_CH2_minus_CH1_V','piezo_sinustilpasning_V'],zip(t,a[:,1],a[:,2],vp,fp))

# 06-09: phase from each record. These are fitted, normalized waves, never raw data.
for k,r in enumerate(records,6):
    f=r['frequency_Hz'];T=1/f;lead=-r['phase_deg'];delta=lead/(360*f)
    tt=np.linspace(-.25*T,1.2*T,1000)
    ii=np.cos(2*np.pi*f*tt);vv=np.cos(2*np.pi*f*tt-np.deg2rad(lead))
    fig,ax=plt.subplots(figsize=(8,4.8))
    ax.plot(tt*1e6,ii,color=COL['r'],label='Strøm, normaliseret sinustilpasning')
    ax.plot(tt*1e6,vv,color=COL['p'],label='Piezospænding, normaliseret sinustilpasning')
    ax.axvline(0,color=COL['r'],lw=.8,ls=':');ax.axvline(delta*1e6,color=COL['p'],lw=.8,ls=':')
    ax.annotate('',xy=(0,1.22),xytext=(delta*1e6,1.22),arrowprops=dict(arrowstyle='<->',color='#333333'))
    ax.text(.56*T*1e6,1.20,f'Faseforspring: {lead:.2f}°\nTidsforspring: {delta*1e6:.2f} µs',va='center',fontsize=10)
    ax.set_ylim(-1.15,1.55);ax.legend(loc='lower left',fontsize=8)
    style(ax,'Tid relativt til strømmens positive maksimum [µs]','Normaliseret amplitude [−]')
    ax.set_title(f'{r["file"]}: strømmen ligger foran piezospændingen')
    fig.tight_layout()
    name=f'{k:02d}_{r["file"]}_fase'
    save(fig,name,f'{r["file"]}: faseforspring',r['file']+'.csv; fase fra sinustilpasning',
         r'Normaliserede sinustilpasninger fra \texttt{'+r['file'].replace('_',r'\_')+r'}. Strømmens fase findes fra spændingen over testmodstanden. Amplituderne er normaliseret hver for sig, så figuren alene viser faseforholdet. Tidsforspring og fase er to udtryk for samme tilpassede faseforskel.',r['file'] in ('scope_21','scope_23'),
         'Kurverne er tilpasninger, ikke rå samples. Normalisering ændrer ikke fasen.')
    series_csv(name,['relativ_tid_s','stroem_normaliseret','piezospaending_normaliseret'],zip(tt,ii,vv))

# 10: repeated local capacitance estimates, not a claimed total confidence interval.
Cs=np.array([r['Cseries_nF'] for r in records[:3]]);mean=Cs.mean()
fig,ax=plt.subplots(figsize=(7.5,4.5))
ax.plot([1,2,3],Cs,'o',ms=8,color=COL['p'],label='Beregnet lokal seriekapacitans')
ax.axhline(mean,color=COL['model'],ls='--',label=f'Gennemsnit: {mean:.1f} nF')
for i,c in enumerate(Cs,1):ax.annotate(f'{c:.1f} nF',(i,c),xytext=(0,10),textcoords='offset points',ha='center')
ax.set_xticks([1,2,3],['scope_20','scope_21','scope_22']);ax.set_xlim(.6,3.4);ax.set_ylim(124,134)
style(ax,'Gentagelse ved ca. 1 kHz','Ækvivalent seriekapacitans [nF]');ax.legend(loc='upper right')
ax.set_title('Gentagelighed ved 1 kHz');fig.tight_layout()
save(fig,'10_kapacitans_gentagelighed','Gentagelighed ved 1 kHz','scope_20–22.csv',
     r'Ækvivalent seriekapacitans fra de tre kontrolmålinger ved ca. 1 kHz. Gennemsnittet er ca. $128{,}5\,\mathrm{nF}$. Spredningen viser gentageligheden og omfatter ikke alle bidrag til måleusikkerheden.',True)

# 11: interpret the complex impedance at the operating frequency.
r=records[-1];z=complex(r['Rseries_ohm'],r['Xseries_ohm'])
fig,ax=plt.subplots(figsize=(7.2,5.4))
ax.axhline(0,color='gray',lw=.8);ax.axvline(0,color='gray',lw=.8)
ax.annotate('',xy=(z.real,z.imag),xytext=(0,0),arrowprops=dict(arrowstyle='->',lw=2,color=COL['p']))
ax.plot([0,z.real],[0,0],color=COL['r'],lw=2);ax.plot([z.real,z.real],[0,z.imag],ls='--',color=COL['in'])
ax.add_patch(Arc((0,0),85,85,theta1=r['phase_deg'],theta2=0,color=COL['p'],lw=1.1))
ax.text(7,12,f'R = {z.real:.1f} Ω',color=COL['r'])
ax.text(z.real+10,z.imag*.48,f'X = {z.imag:.1f} Ω',color=COL['in'])
ax.text(-72,-135,f'|Z| = {abs(z):.1f} Ω\nθ = {r["phase_deg"]:.1f}°',color=COL['p'])
ax.text(105,-215,'Z ≈ 44,0 − j262,9 Ω\nved ca. 4 kHz',bbox=dict(facecolor='white',edgecolor='#cccccc',boxstyle='round,pad=.6'))
ax.set_xlim(-100,270);ax.set_ylim(-300,45);ax.set_aspect('equal',adjustable='box')
style(ax,'Re(Z) [Ω]','Im(Z) [Ω]');ax.set_title('Kompleks impedans fra scope_23');fig.tight_layout()
save(fig,'11_kompleks_impedans_4kHz','Kompleks impedans ved 4 kHz','scope_23.csv',
     r'Kompleks impedans bestemt fra kontrolmålingen ved ca. 4 kHz. Realdelen er ca. $44{,}0\,\Omega$, mens imaginærdelen er ca. $-262{,}9\,\Omega$. Den negative imaginærdel viser overvejende kapacitiv opførsel ved målefrekvensen.',True)

def bode_axes(title):
    fig,axs=plt.subplots(2,1,sharex=True,figsize=(8,6))
    for ax in axs:ax.set_xscale('log');ax.grid(which='both',alpha=.25)
    axs[0].set_ylabel(r'$20\log_{10}(|Z|/1\,\Omega)$ [dB]')
    axs[1].set_ylabel('Impedansens fase [grader]');axs[1].set_xlabel('Frekvens [Hz]')
    fig.suptitle(title,fontsize=12)
    return fig,axs

# 12: model, distinct from new measured control points.
ff=np.geomspace(500,10000,800);zz=rs+1/(1j*2*np.pi*ff*cs)
fig,axs=bode_axes('Serie-RC-model og kontrolmålinger')
axs[0].plot(ff,20*np.log10(abs(zz)),color=COL['model'],label=f'Model: Rs = {rs:.1f} Ω, Cs = {cs*1e9:.1f} nF')
axs[1].plot(ff,np.angle(zz,deg=True),color=COL['model'])
for i,r in enumerate(records):
    label='Kontrolmålinger ved 1 kHz' if i==0 else ('Tilpasningspunkt ved 4 kHz' if i==3 else None)
    marker='o' if i<3 else 'x';color=COL['p'] if i<3 else 'black'
    axs[0].plot(r['frequency_Hz'],20*np.log10(r['Zabs_ohm']),marker=marker,color=color,ls='none',label=label)
    axs[1].plot(r['frequency_Hz'],r['phase_deg'],marker=marker,color=color,ls='none')
axs[0].legend(fontsize=8);axs[1].set_xticks([500,1000,2000,4000,10000],['500','1000','2000','4000','10000'])
fig.tight_layout(rect=(0,0,1,.95))
save(fig,'12_bode_seriemodel','Bodeplot af serie-RC-modellen','Model fra scope_23; kontrolpunkter scope_20–23',
     r'Bodeplot af seriemodellen $Z(j\omega)=R_s+1/(j\omega C_s)$ med $R_s\approx44{,}0\,\Omega$ og $C_s\approx151{,}3\,\mathrm{nF}$. Den sammenhængende kurve er beregnet fra modellen. Punkterne er beregnet fra måledata. Modellen er tilpasset ved 4 kHz; afvigelsen ved 1 kHz viser dens begrænsning.',True,
     'Dette er et modelbodeplot, ikke et målt sammenhængende frekvenssweep.')
series_csv('12_bode_seriemodel',['f_Hz','Z_real_ohm','Z_imag_ohm','Z_abs_ohm','magnitude_dB_re_1ohm','phase_deg'],zip(ff,zz.real,zz.imag,abs(zz),20*np.log10(abs(zz)),np.angle(zz,deg=True)))

# 13: original sweep preserved as evidence, not silently merged with controls.
fig,axs=bode_axes('Oprindelig måleserie og efterfølgende kontrolmålinger')
for data,color,marker,label in [(OLD,COL['grey'],'x','Oprindelig serie, scope_3–14'),(records,COL['p'],'o','Kontrolserie, scope_20–23')]:
    fr=[r.get('frequency_Hz',r.get('f_Hz')) for r in data]
    axs[0].plot(fr,[20*np.log10(r['Zabs_ohm']) for r in data],ls='none',marker=marker,color=color,label=label)
    axs[1].plot(fr,[r['phase_deg'] for r in data],ls='none',marker=marker,color=color)
axs[0].legend(fontsize=8);axs[1].set_xticks([500,1000,2000,4000,10000],['500','1000','2000','4000','10000'])
fig.tight_layout(rect=(0,0,1,.95))
save(fig,'13_bode_maalepunkter_kvalitetskontrol','Bodeplot: oprindelige data og kontrolserie','scope_3–14 og scope_20–23',
     r'Impedansens størrelse og fase beregnet fra den oprindelige måleserie og de efterfølgende kontrolmålinger. Der er afvigelser ved samme frekvens, især ved 4 kHz. Serierne vises derfor særskilt og forbindes ikke til én fælles målekurve.',False,
     'Bruges til diskussion af datakvalitet; årsagen til afvigelserne er ikke fastslået.')

# 14: local series capacitance is a frequency-dependent equivalent, not a constant physical C.
fig,ax=plt.subplots(figsize=(8,4.7))
ax.set_xscale('log')
ax.plot([r['f_Hz'] for r in OLD],[r['Cs_nF'] for r in OLD],'x',color=COL['grey'],label='Oprindelig serie')
ax.plot([r['frequency_Hz'] for r in records],[r['Cseries_nF'] for r in records],'o',color=COL['p'],label='Kontrolserie')
ax.set_xticks([500,1000,2000,4000,10000],['500','1000','2000','4000','10000'])
style(ax,'Frekvens [Hz]','Lokal ækvivalent seriekapacitans [nF]');ax.legend();ax.set_title('Kapacitansestimater og frekvens');fig.tight_layout()
save(fig,'14_kapacitans_frekvens_kvalitetskontrol','Frekvens og lokal seriekapacitans','scope_3–14 og scope_20–23',
     r'Lokal ækvivalent seriekapacitans beregnet som $C_s=-1/(2\pi f\,\mathrm{Im}(Z))$. Værdierne afhænger af frekvensen, og de to måleserier afviger. Figuren dokumenterer ikke én konstant kapacitans eller en entydig årsag til afvigelserne.',False)

# 15-17: each discharge file explicitly referenced or needed as context.
for k,n in enumerate([17,18,19],15):
    a=load(n);t=a[:,0]*1e6;vp=a[:,1]-a[:,2]
    fig,axs=plt.subplots(2,1,sharex=True,figsize=(8.5,5.9))
    axs[0].plot(t,a[:,1],color=COL['r'],lw=.9,label='CH1: forsyning')
    axs[0].plot(t,a[:,2],color=COL['in'],lw=.9,label='CH2: kollektor')
    axs[1].plot(t,vp,color=COL['p'],lw=.9,label='Piezo: rå CH1 − CH2')
    for ax in axs:ax.legend(loc='upper right');style(ax,'','Spænding [V]')
    axs[1].set_xlabel('Tid [µs]')
    title=f'scope_{n}: '+('zoomindstilling til afladningens slutning' if n==19 else 'oversigt over alarmkredsløbets signaler')
    fig.suptitle(title,fontsize=12)
    if n==19:
        axs[0].axhline(8.1347362082,color=COL['grey'],ls=':',lw=1)
        axs[0].text(.015,.07,'CH2 er klippet i den lave del af signalet',transform=axs[0].transAxes,fontsize=9,
                    bbox=dict(facecolor='white',edgecolor='none',alpha=.9))
        axs[1].text(.015,.92,'Piezospændingen er kun gyldig, hvor CH2 ikke er klippet',transform=axs[1].transAxes,fontsize=9,
                    bbox=dict(facecolor='white',edgecolor='none',alpha=.9))
    fig.tight_layout(rect=(0,0,1,.96))
    note='CH2 er klippet tidligt i perioden. Kun slutningen må bruges kvantitativt.' if n==19 else ''
    caption=(r'Spændinger fra \texttt{scope\_'+str(n)+r'}. CH1 måler forsyningen, og CH2 måler kollektorens spænding mod fælles GND. Piezospændingen beregnes som CH1 minus CH2. '+
             (r'CH2 er klippet i den lave del af signalet; den afledte piezospænding er dér ugyldig. Optagelsen anvendes kun til afladningens slutning.' if n==19 else r'Figuren viser det målte forløb uden eksponentialtilpasning.'))
    name=f'{k:02d}_scope_{n}_oversigt'
    save(fig,name,title,f'scope_{n}.csv og .txt',caption,n!=17,note)
    series_csv(name,['tid_s','CH1_V','CH2_V','piezo_CH1_minus_CH2_V','eksporteret_Math_V'],zip(a[:,0],a[:,1],a[:,2],vp,a[:,3]))

# 18: timing is from equivalent edges; trigger time alone is not physical t=0.
a=load(17);t=a[:,0]*1e6;vp=a[:,1]-a[:,2]
fig,ax=plt.subplots(figsize=(8.5,4.7));ax.plot(t,vp,color=COL['p'],lw=.9,label='Piezo: rå CH1 − CH2')
for x in [-136.5,-11.5,113.5]:ax.axvline(x,color='gray',ls=':',lw=.9)
for y,x0,x1,text in [(13.2,-136.5,113.5,'Periode ≈ 250 µs → 4 kHz'),(12.3,-136.5,-11.5,'Slukketid ≈ 125 µs')]:
    ax.annotate('',xy=(x0,y),xytext=(x1,y),arrowprops=dict(arrowstyle='<->',lw=1.1,color='#333333'))
    ax.text((x0+x1)/2,y+.14,text,ha='center',fontsize=9)
ax.set_ylim(-.6,14);style(ax,'Tid i eksporten [µs]','Piezospænding [V]');ax.set_title('Målt periode og slukketid, scope_17');fig.tight_layout()
save(fig,'18_periode_og_slukketid','Periode og slukketid','scope_17.csv; karakteristiske forsyningsspring',
     r'Periode og slukketid bestemt fra tilsvarende skiftehændelser i \texttt{scope\_17}. Gentagelsesperioden er ca. $250\,\mu\mathrm{s}$ og slukketiden ca. $125\,\mu\mathrm{s}$. Nulpunktet på eksportens tidsakse er oscilloskopets reference og er ikke automatisk afladningens begyndelse.',True)

# 19: actual V0 extraction, separately from clipped scope_19.
a=load(18);t=a[:,0]*1e6;vp=a[:,1]-a[:,2]
fig,ax=plt.subplots(figsize=(8.5,4.8));ax.plot(t,vp,color=COL['p'],lw=.9,label='Piezo: rå CH1 − CH2')
for i,start in enumerate([-136.25,113.5]):
    lo,hi=start-5,start-1;mask=(t>=lo)&(t<=hi);mean=vp[mask].mean()
    ax.axvspan(lo,hi,color=COL['r'],alpha=.35,label='Referencevinduer før afladning' if i==0 else None)
    ax.annotate(f'{mean:.3f} V',xy=((lo+hi)/2,mean),xytext=((lo+hi)/2-40,8.6),
                arrowprops=dict(arrowstyle='->',color=COL['r']),fontsize=9)
ax.axhline(V0,color=COL['r'],ls='--',lw=.9,label=f'Samlet reference V₀ ≈ {V0:.2f} V')
style(ax,'Tid i eksporten [µs]','Piezospænding [V]');ax.legend(loc='lower right');ax.set_title('Bestemmelse af startreference fra scope_18');fig.tight_layout()
save(fig,'19_startspaending_scope_18','Startspænding som reference','scope_18.csv; vinduer [-141,25; -137,25] og [108,5; 112,5] µs',
     r'Startreference bestemt fra to korte vinduer med opladet piezo i \texttt{scope\_18}. Middelværdien er ca. $V_0=11{,}49\,\mathrm{V}$. Denne reference fra oversigtsoptagelsen bruges ved vurdering af den efterfølgende, delvist klippede optagelse \texttt{scope\_19}.',True,
     'Referencen kommer fra en anden optagelse under den oplyste samme forsøgsopstilling.')

# 20: actual transient vs locally identified model; no refitting of model to the transient.
a=load(18);t=a[:,0]*1e6;vp=a[:,1]-a[:,2]
fig,ax=plt.subplots(figsize=(8.3,4.9))
for i,start in enumerate([-136.25,113.5]):
    m=(t>=start)&(t<=start+124.5)
    ax.plot(t[m]-start,vp[m]/V0,lw=.9,alpha=.8,label=f'Målt afladning {i+1}, scope_18')
tt=np.linspace(0,125,500);vv=226/(226+rs)*np.exp(-tt*1e-6/((226+rs)*cs))
ax.plot(tt,vv,color=COL['model'],ls='--',lw=1.7,label='Serie-RC-model fra 4 kHz-målingen')
style(ax,'Tid efter identificeret slukkehændelse [µs]',r'$v_P/V_0$ [−]');ax.set_xlim(0,125);ax.set_ylim(-.05,1.1)
ax.legend();ax.set_title('Afladningsmåling og modelberegning');fig.tight_layout()
save(fig,'20_afladning_model_og_maaling','Sammenligning af afladningsmodel og måling','scope_18.csv; modelparametre fra scope_23.csv',
     r'Målt afladning fra \texttt{scope\_18} sammenholdt med seriemodellen bestemt ved ca. 4 kHz. Modellen bruger $R=226\,\Omega$, $R_s\approx44{,}0\,\Omega$ og $C_s\approx151{,}3\,\mathrm{nF}$. Modelkurven er ikke tilpasset afladningsdataene. Afvigelsen viser, at den lokale sinusmodel ikke gengiver hele transienten.',True)
series_csv('20_model_afladning',['tid_s','model_vP_div_V0'],zip(tt*1e-6,vv))

# 21: six samples in each fixed final window; signed wave and +/- criterion.
a=load(19);t=a[:,0]*1e6;vp=a[:,1]-a[:,2]
fig,ax=plt.subplots(figsize=(8.5,5.1));window_rows=[]
for i,(start,on) in enumerate(zip([-387,-137,113,363],[-262,-12,238,488]),1):
    m=(t>=start+115)&(t<=on+.5)
    line=ax.plot(t[m]-start,vp[m],'.-',lw=1,ms=3.5,label=f'Periode {i}')[0]
    window=(t>=on-3)&(t<=on-.5)
    ax.scatter(t[window]-start,vp[window],color=line.get_color(),s=26,zorder=4)
    for row,v in zip(a[window],vp[window]):window_rows.append([i,row[0],row[1],row[2],v,v/V0*100])
ax.axhline(.01*V0,color='#b53b2d',ls='--',label=f'±1 % af {V0:.2f} V')
ax.axhline(-.01*V0,color='#b53b2d',ls='--')
ax.axhline(0,color='gray',lw=.8);ax.axvspan(122,124.5,color='gray',alpha=.12,label='Målevindue')
ax.axvline(125,color='#333333',ls=':',label='Næste indkobling')
ax.set_xlim(115,125.5);ax.set_ylim(-.15,.45);style(ax,'Tid efter identificeret slukkehændelse [µs]','Piezospænding [V]')
ax.legend(ncol=2,fontsize=8,loc='upper right');ax.set_title('Restspænding i fire perioder, scope_19');fig.tight_layout()
save(fig,'21_scope_19_restspaending','Restspænding før næste opladning','scope_19.csv; V0 fra scope_18.csv',
     r'Restspændingen i fire perioder fra \texttt{scope\_19}. For hver periode undersøges de seks samples fra 3 til $0{,}5\,\mu\mathrm{s}$ før næste indkobling. De stiplede linjer viser $\pm1\,\%$ af startreferencen $11{,}49\,\mathrm{V}$. Alle samples i disse vinduer ligger inden for grænserne. Resultatet gælder de undersøgte vinduer og erstatter ikke en samlet usikkerhedsvurdering.',True)
series_csv('21_scope_19_valgte_samples',['periode','tid_i_eksport_s','CH1_V','CH2_V','vP_V','vP_div_V0_pct'],window_rows)

# 22: conservative within-window sample statistic, not the signed mean.
values=[r['max_abs_percent_V0'] for r in REST['windows']]
fig,ax=plt.subplots(figsize=(7.5,4.5));bars=ax.bar([1,2,3,4],values,width=.5,color=COL['p'])
ax.axhline(1,color='#b53b2d',ls='--',label='Valgt designkriterium: 1 %')
for i,v in enumerate(values,1):ax.text(i,v+.035,f'{v:.2f} %',ha='center')
ax.set_ylim(0,1.22);ax.set_xticks([1,2,3,4]);style(ax,'Periode',r'Største $|v_P|/V_0$ i målevinduet [%]');ax.legend()
ax.set_title('Største absolutte restspænding i hvert slutvindue');fig.tight_layout()
save(fig,'22_restspaending_procent','Restspænding i procent','scope_19.csv; scope_18.csv som startreference',
     r'Største absolutte spænding blandt de seks samples i hvert slutvindue, divideret med $V_0\approx11{,}49\,\mathrm{V}$. Resultaterne er ca. $0{,}49$, $0{,}50$, $0{,}64$ og $0{,}49\,\%$. Det er samplemaksima i de valgte vinduer, ikke garanterede maksimumværdier for alle driftsforhold.',True)

# 23-24: transparent evidence of correction/export consistency.
a=load(23);t=a[:,0]*1e6;vp=a[:,2]-a[:,1]
fig,ax=plt.subplots(figsize=(8,4.5));m=(t>=0)&(t<=500)
ax.plot(t[m],vp[m],color=COL['p'],label='Korrekt piezospænding: CH2 − CH1',lw=1)
ax.plot(t[m],a[m,3],color=COL['grey'],label='Eksporteret Math: CH1 − CH2',lw=.8)
ax.plot(t[m],-a[m,3],color=COL['model'],ls='--',label='Eksporteret Math med vendt fortegn',lw=.8)
style(ax,'Tid [µs]','Spænding [V]');ax.legend(fontsize=8);ax.set_title('Fortegnskontrol af Math i scope_23');fig.tight_layout()
save(fig,'23_math_fortegn_scope_23','Fortegn i sinusmålingens Math-kurve','scope_23.csv og .txt',
     r'Kontrol af Math-fortegnet i \texttt{scope\_23}. Den gemte Math-funktion er CH1 minus CH2, mens piezospændingen i denne opstilling er CH2 minus CH1. Beregningerne anvender forskellen mellem de rå kanaler. Mindre forskelle til den fortegnsvendte Math-eksport skyldes ikke fortegnet alene; årsagen er ikke bestemt.',False)

a=load(19);t=a[:,0]*1e6;vp=a[:,1]-a[:,2];m=(t>=-272)&(t<=-262)
fig,axs=plt.subplots(2,1,sharex=True,figsize=(8,5.6))
axs[0].plot(t[m],vp[m],'.-',label='Rå CH1 − CH2',color=COL['p'],ms=3)
axs[0].plot(t[m],a[m,3],'.--',label='Eksporteret Math',color=COL['model'],ms=3)
axs[0].legend();style(axs[0],'','Piezospænding [V]')
axs[1].plot(t[m],(vp[m]-a[m,3])*1000,'.-',color=COL['grey'],ms=3)
axs[1].axhline(0,color='gray',lw=.8);style(axs[1],'Tid i eksporten [µs]','Forskel [mV]')
fig.suptitle('Kontrol af rå kanaler og Math i scope_19',fontsize=12);fig.tight_layout(rect=(0,0,1,.95))
save(fig,'24_math_og_raadata_scope_19','Kontrol af Math-eksport','scope_19.csv',
     r'Sammenligning mellem rå CH1 minus CH2 og den eksporterede Math-kurve i et udsnit af \texttt{scope\_19}. Nederst vises forskellen. Figuren er en konsistenskontrol af eksporten og er ikke en kalibrering af prober eller oscilloskop.',False)

print('24 figurer er gemt i mappen figurer som PNG og SVG.')
