"""Read-only public API probe; bounded bodies, TLS verification, no credentials."""
import json
from pathlib import Path
from urllib.request import Request,urlopen
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/network/probes'
OUT.mkdir(parents=True,exist_ok=True)
services={
    'weather':'https://api.open-meteo.com/v1/forecast?latitude=39.9042&longitude=116.4074&current=temperature_2m,weather_code&daily=temperature_2m_min,temperature_2m_max,precipitation_probability_max&forecast_days=3&timezone=Asia%2FShanghai',
    'quote':'https://v1.hitokoto.cn/?c=i&c=d&max_length=64',
    **{word:'https://api.dictionaryapi.dev/api/v2/entries/en/'+word for word in ['sun','moon','river','apple','forest','dream','cloud','friend']},
}
report={}
for name,url in services.items():
    try:
        with urlopen(Request(url,headers={'User-Agent':'Passport-Pocket-Suite/1.0'}),timeout=12) as response:
            data=response.read(8193)
            if len(data)>8192:raise ValueError('Response exceeds device limit')
            json.loads(data)
            (OUT/(name+'.json')).write_bytes(data)
            report[name]={'status':response.status,'bytes':len(data)}
    except Exception as exc:
        report[name]={'error':type(exc).__name__+': '+str(exc)}
    print(name,report[name],flush=True)
(OUT/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
