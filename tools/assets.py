#!/usr/bin/env python3
"""Offline Mini DAYZ Original artwork compiler. Runtime data contains no Construct.

Input: a legally obtained Original 1.4.1 www/original_docs directory containing
data.js and images/. Output: CDZA v2 little-endian directory + indexed sprites.
The input runtime is never copied, evaluated or linked into CalcDayZ.
"""
from __future__ import annotations
import argparse, hashlib, json, re, struct, sys
from pathlib import Path
from PIL import Image

MAGIC = b'CDZA'
HEADER = struct.Struct('<4sHHIIIIII')
ENTRY = struct.Struct('<IIHHHH')
COLORS = [(0, 0, 0), (15, 19, 17), (26, 31, 27), (47, 53, 43),
          (80, 84, 65), (121, 128, 96), (179, 184, 146), (230, 228, 202),
          (247, 242, 216), (132, 39, 30), (205, 66, 43), (238, 161, 61),
          (92, 140, 134), (49, 87, 88), (64, 90, 47), (125, 151, 65),
          (67, 59, 48), (120, 102, 75), (173, 155, 111), (77, 82, 84),
          (121, 133, 142), (183, 198, 200), (20, 31, 38), (42, 56, 71)]

def rgb565(c):
    return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | (c[2] >> 3)

def ident(s):
    return re.sub('[^A-Z0-9]+', '_', s.upper()).strip('_') or 'DEFAULT'

def compile_assets(source: Path, output: Path, include: Path, cfile: Path):
    source = source.resolve()
    raw = (source / 'data.js').read_bytes()
    project = json.loads(raw.decode('utf-8-sig'))['project']
    if project[16] != '1.4.1' or project[26] != 'Mini DAYZ':
        raise ValueError('Expected Mini DAYZ Original 1.4.1 source metadata')
    sheets, frames, names, aliases, inputs = {}, [], {}, {}, {}
    frames.append(Image.new('RGBA', (1, 1)))
    def sheet(name):
        if name not in sheets:
            path = source / name
            sheets[name] = Image.open(path).convert('RGBA')
            inputs[name] = hashlib.sha256(path.read_bytes()).hexdigest()
        return sheets[name]
    def add(image, name):
        n = len(frames)
        frames.append(image)
        names[name] = n
        return n
    for ti, obj in enumerate(project[3]):
        if len(obj) < 8 or not isinstance(obj[7], list):
            continue
        animations = obj[7]
        for ai, animation in enumerate(animations):
            if not isinstance(animation, list) or len(animation) < 8:
                continue
            seq = animation[7]
            if not isinstance(seq, list) or not seq or not isinstance(seq[0], list):
                continue
            if not isinstance(seq[0][0], str) or not seq[0][0].startswith('images/'):
                continue
            base = Path(seq[0][0]).stem.split('-sheet')[0]
            aname = ident(animation[0])
            first = len(frames)
            aliases[f'T{ti}_{aname}'] = first
            aliases[f'T{ti}_A{ai}'] = first
            aliases.setdefault(ident(base) + '_' + aname, first)
            aliases.setdefault(ident(base), first)
            aliases[f'T{ti}_{aname}_COUNT'] = len(seq)
            for fi, f in enumerate(seq):
                im = sheet(f[0]).crop((f[2], f[3], f[2]+f[4], f[3]+f[5]))
                # Integer nearest-neighbor preserves pixel-art edges. World pixels
                # become half size; large menu artwork is capped to the viewport.
                # Inventory/ground icons keep their original small source size;
                # world loot explicitly fits them to a 10px box at runtime.
                divisor=1 if ti==6 or animation[0]=='on_ground' else 2
                w, h = max(1, (im.width+divisor-1)//divisor), max(1, (im.height+divisor-1)//divisor)
                factor = min(1, 320/w, 264/h)
                w, h = max(1, round(w*factor)), max(1, round(h*factor))
                add(im.resize((w, h), Image.Resampling.NEAREST), f'T{ti}_A{ai}_F{fi}')
    # Native 16px world tile swatches extracted from the original atlases.
    ground = sheet('images/ground_lvl1_tilemap.png')
    tile_sources = {
        'TILE_GRASS': ('images/ground_lvl1_tilemap.png', (60, 60, 90, 90)),
        'TILE_DIRT': ('images/ground_lvl1_tilemap.png', (0, 0, 30, 30)),
        'TILE_ROAD': ('images/ground_lvl1_tilemap.png', (0, 30, 30, 60)),
        'TILE_SAND': ('images/tilemap_sand.png', (60, 60, 90, 90)),
        'TILE_WATER': ('images/tilemap_water.png', (60, 60, 90, 90)),
        'TILE_FLOOR': ('images/tilemap_bunker.png', (0, 0, 30, 30)),
        'TILE_WALL': ('images/tilemap_bunker.png', (0, 30, 30, 60)),
        'UI_RUST': ('images/bg_rust.png', (0, 0, 32, 32)),
    }
    for name, (path, crop) in tile_sources.items():
        aliases[name] = add(sheet(path).crop(crop).resize((16,16), Image.Resampling.NEAREST), name)
    for name,path in [('MENU_SKY','images/tiledbgmenu_sky_sprite-sheet0.png'),
                      ('MENU_CITY','images/tiledbgmenu_city_up.png')]:
        im=sheet(path);im=im.resize((320,max(1,im.height*320//im.width)),Image.Resampling.NEAREST)
        aliases[name]=add(im,name)
    # Histogram sampling over all real source crops yields a single fixed palette.
    samples = []
    for im in frames:
        pix = list(im.getdata())
        step = max(1, len(pix)//256)
        samples.extend(p[:3] for p in pix[::step] if p[3] >= 128)
    strip = Image.new('RGB', (len(samples), 1)); strip.putdata(samples)
    q = strip.quantize(colors=256-len(COLORS), method=Image.Quantize.MEDIANCUT)
    qp = q.getpalette()
    palette = COLORS + [tuple(qp[i:i+3]) for i in range(0,(256-len(COLORS))*3,3)]
    palette_image = Image.new('P', (1,1)); palette_image.putpalette(sum((list(c) for c in palette),[]))
    # A transparent pixel is always zero. Opaque black uses nearest nonzero.
    encoded, directories, digest_map = bytearray(), [], {}
    for im in frames:
        indexed = list(im.convert('RGB').quantize(palette=palette_image, dither=Image.Dither.NONE).getdata())
        alpha = list(im.getchannel('A').getdata())
        indexed = bytes(0 if a < 128 else (v or 1) for a,v in zip(alpha,indexed))
        sparse = bytearray()
        for y in range(im.height):
            row = indexed[y*im.width:(y+1)*im.width]; x=0
            while x < im.width:
                start=x; transparent=row[x]==0
                while x<len(row) and (row[x]==0)==transparent and x-start<127: x+=1
                sparse.append((x-start) | (128 if transparent else 0))
                if not transparent: sparse.extend(row[start:x])
            sparse.append(0)
        use_sparse = len(sparse)<len(indexed)
        data = bytes(sparse) if use_sparse else indexed
        flags = int(use_sparse) | (2 if 0 not in indexed else 0)
        # Most original actor layers use fewer than16 colors. A local nibble
        # palette keeps full-resolution artwork within calculator flash budgets.
        used=sorted(set(indexed)-{0})
        if len(used)<=15:
            local=[0]+used;mapping={v:i for i,v in enumerate(local)}
            packed=bytearray();packed_sparse=bytearray()
            for y in range(im.height):
                row=indexed[y*im.width:(y+1)*im.width]
                for x in range(0,im.width,2):
                    packed.append(mapping[row[x]]|((mapping[row[x+1]] if x+1<im.width else 0)<<4))
                x=0
                while x<im.width:
                    start=x;transparent=row[x]==0
                    while x<im.width and (row[x]==0)==transparent and x-start<127:x+=1
                    packed_sparse.append((x-start)|(128 if transparent else 0))
                    if not transparent:
                        for k in range(start,x,2):
                            packed_sparse.append(mapping[row[k]]|((mapping[row[k+1]] if k+1<x else 0)<<4))
                packed_sparse.append(0)
            local_bytes=bytes(local+[0]*(16-len(local)))
            four_sparse=len(packed_sparse)<len(packed)
            four_data=local_bytes+bytes(packed_sparse if four_sparse else packed)
            if len(four_data)<len(data):
                data=four_data;flags=(flags&2)|4|int(four_sparse)
        key = (im.width, im.height, flags, data)
        if key not in digest_map:
            digest_map[key] = len(encoded)
            encoded.extend(data)
        directories.append((digest_map[key],len(data),im.width,im.height,flags,0))
    directory_offset = HEADER.size+512
    data_offset = directory_offset+len(directories)*ENTRY.size
    blob=bytearray(HEADER.size)
    blob.extend(struct.pack('<256H',*(rgb565(c) for c in palette)))
    for off,size,w,h,flags,reserved in directories:
        blob.extend(ENTRY.pack(data_offset+off,size,w,h,flags,reserved))
    blob.extend(encoded)
    include.parent.mkdir(parents=True,exist_ok=True)
    lines=['/* Generated by tools/assets.py from Original 1.4.1. Do not edit. */',
           '#ifndef CDZ_ASSET_IDS_H','#define CDZ_ASSET_IDS_H',
           f'#define CDZ_ASSET_COUNT {len(frames)}u']
    for name,value in sorted(aliases.items()): lines.append(f'#define CDZ_SPR_{name} {value}u')
    lines.extend(['#endif','']);include.write_text('\n'.join(lines))
    cfile.parent.mkdir(parents=True,exist_ok=True)
    cfile.write_text('/* Generated fixed RGB565 palette; artwork retains original ownership. */\n'
                    '#include "cdz/render.h"\nconst uint16_t cdz_palette[256] = {\n'+
                    ',\n'.join('    '+','.join(f'0x{rgb565(c):04x}' for c in palette[i:i+8]) for i in range(0,256,8))+'\n};\n')
    anim_lines=['/* Generated source animation identities. Records live in CDZA v2. */']
    animation_offset=len(blob);anim_indices={}
    for ti,obj in enumerate(project[3]):
        if f'T{ti}_IDLE_DOWN' not in aliases:continue
        directions=['DOWN','UP','RIGHT','LEFT']
        idle=[aliases.get(f'T{ti}_IDLE_{d}',aliases[f'T{ti}_IDLE_DOWN']) for d in directions]
        run=[aliases.get(f'T{ti}_RUN_{d}',idle[i]) for i,d in enumerate(directions)]
        counts=[aliases.get(f'T{ti}_RUN_{d}_COUNT',1) for d in directions]
        anim_indices[ti]=len(anim_indices)
        anim_lines.append(f'#define CDZ_ANIM_T{ti} {anim_indices[ti]}u')
        blob.extend(struct.pack('<8H4B',*idle,*run,*counts))
    anim_lines.extend([f'#define CDZ_ANIMATION_COUNT {len(anim_indices)}u',''])
    cfile.with_name('animations.inc').write_text('\n'.join(anim_lines))
    # The source instances carry their stable localization/item ID in variable15.
    # Resolve artwork by that explicit identity, never by GUI frame position.
    item_types={}
    for layout in project[5]:
        for layer in layout[6]:
            for inst in layer[14]:
                values=[v[0] if isinstance(v,list) and len(v)==1 else v for v in inst[3]]
                if len(values)>15 and type(values[15]) is int and values[15]>=151 and isinstance(values[10],str):
                    item_types[values[15]]=inst[1]
    # Gray shirt has a type definition but no pre-placed default instance.
    item_types.setdefault(351,64)
    # The three utility knives share the original knife_any held animation.
    for item in (42,43,44):item_types[item]=637
    equipment_offset=len(blob)
    equipment_count=max(item_types)+1
    # A direct item-ID index trades 738 archive bytes for smaller native lookup
    # code. The absent identity uses animation255, never a guessed body layer.
    equipment=bytearray(b'\xff\x00\x00'*equipment_count)
    equipment_entries=0
    for item,ti in sorted(item_types.items()):
        key=f'T{ti}_ON_GROUND'
        if f'T{ti}_IDLE_DOWN' in aliases and (key in aliases or item<103):
            icon=aliases[key] if key in aliases else aliases['T6_A0']+item
            struct.pack_into('<BH',equipment,item*3,anim_indices[ti],icon)
            equipment_entries+=1
    blob.extend(equipment)
    cfile.with_name('equipment.inc').write_text('/* Source item identities are archived in CDZA v2. */\n'
        f'#define CDZ_EQUIPMENT_ART_COUNT {equipment_count}u\n')
    # Ground collision follows interior dimensions. Roofs share the original
    # world anchor and can extend far above that footprint (church/hospital).
    building_names=['b_village_green','b_village_yard','b_hospital','b_military_barrack',
        'b_shed','b_gas_station_fueling','b_castle','b_small_shed','b_church',
        'b_police_station','b_fire_station','b_school','b_village_green','b_village_brown',
        'b_village_red','b_village_yellow','b_city_house_1','b_city_house_2','b_city_house_3','b_city_house_4']
    source_frames={}
    for obj in project[3]:
        if len(obj)<8 or not isinstance(obj[7],list):continue
        for animation in obj[7]:
            if not isinstance(animation,list) or len(animation)<8 or not isinstance(animation[7],list) or not animation[7]:continue
            f=animation[7][0]
            if isinstance(f,list) and isinstance(f[0],str):source_frames.setdefault(Path(f[0]).stem.split('-sheet')[0],f)
    building_offset=len(blob)
    for name in building_names:
        roof=source_frames[name];inside=source_frames[name+'_int']
        dx=round(inside[7]*inside[4]-roof[7]*roof[4]);dy=round(inside[8]*inside[5]-roof[8]*roof[5])
        blob.extend(struct.pack('<6H2h',aliases[ident(name)],aliases[ident(name+'_int')],inside[4],inside[5],roof[4],roof[5],dx,dy))
    cfile.with_name('buildings.inc').write_text('/* Source roof/interior geometry is archived in CDZA v2. */\n'
        f'#define CDZ_BUILDING_ART_COUNT {len(building_names)}u\n')
    total=len(blob)
    if total > 2_350_000:
        raise ValueError(f'asset pack {total} bytes exceeds CE artwork budget')
    HEADER.pack_into(blob,0,MAGIC,2,len(frames),total,directory_offset,data_offset,
                     animation_offset,equipment_offset,building_offset)
    output.parent.mkdir(parents=True,exist_ok=True);output.write_bytes(blob)
    manifest={'format':'CDZA','version':2,'source':'Mini DAYZ Original 1.4.1',
              'reference_repository':'https://github.com/NextDev65/MiniDayZ',
              'reference_commit':'40ac9cf58af806e2d7c1c0638f6c3214042239b7',
              'source_data_sha256':hashlib.sha256(raw).hexdigest(),
              'source_inputs':inputs,'frame_count':len(frames),'bytes':total,
              'equipment_source_types':item_types,
              'metadata':{'animations':{'offset':animation_offset,'count':len(anim_indices),'record':'idle:4*u16,run:4*u16,count:4*u8'},
                          'equipment':{'offset':equipment_offset,'count':equipment_count,'active':equipment_entries,'record':'item-ID-indexed animation:u8,icon:u16; animation255 means absent'},
                          'buildings':{'offset':building_offset,'count':len(building_names),'record':'roof:u16,interior:u16,iw:u16,ih:u16,rw:u16,rh:u16,dx:i16,dy:i16'}},
              'sha256':hashlib.sha256(blob).hexdigest(), 'palette_size':256,
              'scale':'world artwork nearest-neighbor 1/2; inventory icons native; building interiors quantized to 32-source-pixel collision cells; source roof anchor/overhang preserved',
              'directory_entry':'offset:u32,length:u32,width:u16,height:u16,flags:u16,reserved:u16',
              'ownership':'Original game artwork belongs to Bohemia Interactive and its creators; not relicensed under the CalcDayZ source license.'}
    output.with_suffix('.manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps({k:manifest[k] for k in ['frame_count','bytes','sha256']},indent=2))

def verify(path: Path):
    b=path.read_bytes();magic,ver,count,size,directory,data,anims,equipment,buildings=HEADER.unpack_from(b)
    assert magic==MAGIC and ver==2 and size==len(b) and directory==544
    assert data==directory+count*ENTRY.size
    assert data<=anims<equipment<buildings<size
    assert (equipment-anims)%20==0 and (buildings-equipment)%3==0 and (size-buildings)%16==0
    anim_count=(equipment-anims)//20
    for off in range(anims,equipment,20):
        values=struct.unpack_from('<8H4B',b,off)
        assert all(v<count for v in values[:8]) and all(values[8:])
        assert all(values[4+i]+values[8+i]<=count for i in range(4))
    for off in range(equipment,buildings,3):
        anim,icon=struct.unpack_from('<BH',b,off)
        assert anim==255 or anim<anim_count
        assert icon<count
    for off in range(buildings,size,16):
        values=struct.unpack_from('<6H2h',b,off)
        assert values[0]<count and values[1]<count and all(values[2:6])
    for i in range(count):
        off,n,w,h,flags,_=ENTRY.unpack_from(b,directory+i*ENTRY.size)
        assert off>=data and off+n<=anims and 0<w<=320 and 0<h<=264
        s=b[off:off+n]
        if flags&4:s=s[16:];n-=16
        if flags&1:
            p=0
            for y in range(h):
                x=0
                while s[p]:
                    token=s[p];p+=1;x+=token&127
                    if not token&128:p+=(token+1)//2 if flags&4 else token
                p+=1
                assert x==w and p<=n
            assert p==n
        else: assert n==((w+1)//2)*h if flags&4 else n==w*h
    print(f'{path}: {count} frames, {len(b)} bytes, verified')

def main():
    ap=argparse.ArgumentParser(description=__doc__);sub=ap.add_subparsers(dest='cmd',required=True)
    cp=sub.add_parser('compile');cp.add_argument('source',type=Path)
    cp.add_argument('--output',type=Path,default=Path('assets/calcdayz.cdza'))
    cp.add_argument('--include',type=Path,default=Path('include/cdz/asset_ids.h'))
    cp.add_argument('--palette-c',type=Path,default=Path('src/render/palette.c'))
    vp=sub.add_parser('verify');vp.add_argument('pack',type=Path)
    args=ap.parse_args()
    if args.cmd=='compile':compile_assets(args.source,args.output,args.include,args.palette_c)
    else:verify(args.pack)

if __name__=='__main__':main()
