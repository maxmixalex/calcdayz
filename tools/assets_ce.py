#!/usr/bin/env python3
"""Package CDZA artwork as read-only archived60000-byte TI-84CE AppVars."""
import argparse, hashlib, json, subprocess, tempfile
from pathlib import Path

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('pack',type=Path,nargs='?',default=Path('assets/calcdayz.cdza'))
    ap.add_argument('--output',type=Path,default=Path('build/ce/assets'))
    ap.add_argument('--convbin',default='convbin')
    args=ap.parse_args();data=args.pack.read_bytes();args.output.mkdir(parents=True,exist_ok=True)
    # This directory contains generated chunks only. Preserve unrelated files,
    # and remove obsolete tail chunks when a newly compiled pack is smaller.
    count=(len(data)+59999)//60000
    for path in args.output.glob('CDZA[0-9][0-9][0-9][0-9].8xv'):
        if int(path.stem[4:])>=count:path.unlink()
    result=[]
    with tempfile.TemporaryDirectory(prefix='calcdayz-assets-') as temporary:
        for index,start in enumerate(range(0,len(data),60000)):
            name=f'CDZA{index:04d}';part=data[start:start+60000]
            raw=Path(temporary)/(name+'.bin');raw.write_bytes(part)
            dest=args.output/(name+'.8xv')
            subprocess.run([args.convbin,'-j','bin','-k','8xv','-r','-n',name,'-i',str(raw),'-o',str(dest),'-l','1'],check=True)
            result.append({'name':name,'offset':start,'payload_bytes':len(part),'file_bytes':dest.stat().st_size,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest()})
    report={'pack_sha256':hashlib.sha256(data).hexdigest(),'chunk_size':60000,'archived':True,
            'parts':result,'total_files_bytes':sum(p['file_bytes'] for p in result)}
    (args.output/'assets-manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f"Created {len(result)} archived AppVars, {report['total_files_bytes']} transfer bytes")

if __name__=='__main__':main()
