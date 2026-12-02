#!/usr/bin/env python3
import json
import argparse
import csv
from pathlib import Path
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description='Inspect Original 1.4.1 data offline; output reference facts, never runtime input.')
parser.add_argument('source', type=Path)
parser.add_argument('--output', required=True, type=Path)
parser.add_argument('--attachments-output', type=Path)
parser.add_argument('--weapons-output', type=Path)
parser.add_argument('--ballistics-output', type=Path)
args = parser.parse_args()
root = args.source
p = json.loads((root / 'data.js').read_text(encoding='utf-8-sig'))['project']
if p[16] != '1.4.1' or p[26] != 'Mini DAYZ':
    raise SystemExit('Expected Mini DAYZ Original 1.4.1 data')
items = {int(e.findtext('id')): {'name': e.findtext('name')} for e in ET.parse(root / 'l_eng_items.xml').getroot()}
types = {}
defaults = {}
instances = {}
for layout in p[5]:
    for layer in layout[6]:
        for inst in layer[14]:
            v = [x[0] if isinstance(x, list) and len(x) == 1 else x for x in inst[3]]
            defaults.setdefault(inst[1], v)
            instances.setdefault(inst[1], inst)
            if len(v) > 15 and type(v[15]) is int and v[15] in items and isinstance(v[10], str):
                types[inst[1]] = v[15]
                items[v[15]].setdefault('instance', v)
                items[v[15]].setdefault('type', inst[1])

def events(e, parents=()):
    if not isinstance(e, list):
        return
    if len(e) >= 7 and e[0] == 0 and (e[1] is None or isinstance(e[1], list)) and isinstance(e[5], list) and isinstance(e[6], list):
        yield e, parents
        if len(e) > 7:
            for child in e[7]:
                yield from events(child, parents + (e,))
    else:
        for child in e:
            if isinstance(child, list):
                yield from events(child, parents)

def literal(expr):
    return expr[1] if isinstance(expr, list) and len(expr) == 2 and expr[0] in (0, 1, 2) else None

def compare(c, obj, variable=None):
    if len(c) < 10 or c[0] != obj or c[1] != 71 or len(c[9]) < 3:
        return None
    q = c[9]
    if variable is not None and q[0][1] != variable:
        return None
    return q[0][1], q[1][1], literal(q[2][1])

uses = p[6][0][1][265][7][6][7]
use_events = uses[1][7] + uses[3][7]
for e in use_events:
    conditions = e[5]
    if not conditions or len(conditions[0]) < 10:
        continue
    c = conditions[0]
    if c[0] != 180 or c[1] != 112:
        continue
    q = c[9]
    ident = literal(q[2][1])
    if ident not in items:
        continue
    r = items[ident]
    for a in e[6]:
        if len(a) > 5 and a[0] == 172 and a[1] in (83, 87):
            v = a[5][0][1]
            n = literal(a[5][1][1])
            if v in (13, 14, 15, 16) and n is not None:
                key = {13:'food',14:'water',15:'health',16:'warmth'}[v]
                r[key] = n * (-1 if a[1] == 87 else 1)
    # Reload's cap comparisons name the gun, capacity and ammunition together.
    for child, ancestors in events(e):
        for a in child[6]:
            if len(a) > 5 and a[0] in types and a[1] == 88 and a[5][0] == [10, 3]:
                cap = literal(a[5][1][1])
                if cap is None or cap <= 0:
                    continue
                if any(compare(c,a[0],3) == (3,4,cap) for c in child[5]):
                    gun = items[types[a[0]]]
                    gun['capacity'] = cap
                    gun['ammo'] = ident

# Weapon selection branches map player numeric weapon modes to source item IDs.
selection = p[6][0][1][265][7][7][7][0][7][0]
weapon_modes = {}
names = {r['instance'][10]:i for i,r in items.items() if 'instance' in r}
for e in selection[7]:
    if not e[5]:
        continue
    test = compare(e[5][0],909,10)
    if not test or test[2] not in names:
        continue
    for a in e[6]:
        if len(a) > 5 and a[0] == 172 and a[1] == 88 and a[5][0][1] in (1,43,4):
            value = literal(a[5][1][1])
            if value is not None:
                weapon_modes[(a[5][0][1],value)] = names[test[2]]

bullet_types = set(next(f[1:] for f in p[4] if f[0] == 910))
fire = p[6][0][1][265][7][2]
for e, parents in events(fire):
    code = None
    interval = None
    for node in parents + (e,):
        for c in node[5]:
            z = compare(c,172)
            if z and z[1] == 0 and (z[0],z[2]) in weapon_modes:
                code = weapon_modes[z[0],z[2]]
            if len(c)>9 and c[0] == -1 and c[1] == 77:
                interval = literal(c[9][0][1])
    if code is not None:
        for a in e[6]:
            if len(a)>5 and a[1] in (73,94) and a[5] and a[5][0][0] == 4:
                bullet = a[5][0][1]
                if bullet in bullet_types and bullet in defaults:
                    b = defaults[bullet]
                    items[code]['damage'] = b[0]
                    items[code]['projectile_type'] = bullet
                    if interval is not None:
                        items[code]['interval'] = interval

if args.attachments_output:
    rows = []
    for event in use_events:
        if not event[5]:
            continue
        c = event[5][0]
        if len(c) < 10 or c[0] != 180 or c[1] != 112:
            continue
        ident = literal(c[9][2][1])
        if ident not in [76,77,78,79,80,81,83,89,90,98]:
            continue
        found = {}
        for e, parents in events(event):
            for a in e[6]:
                if len(a) > 5 and a[0] in types and a[1] == 88 and len(a[5]) == 2:
                    variable = a[5][0][1]
                    value = literal(a[5][1][1])
                    if variable in [16,17,18] and value:
                        found[types[a[0]]] = (variable, value)
        groups = set(found.values())
        if len(groups) != 1:
            raise ValueError(f'Ambiguous attachment slots for {ident}')
        variable, value = next(iter(groups))
        rows.append({'id': ident, 'name': items[ident]['name'],
                     'slot': {16:'scope',17:'muzzle',18:'belt'}[variable],
                     'value': value, 'weapons': ' '.join(str(i) for i in sorted(found))})
    args.attachments_output.parent.mkdir(parents=True, exist_ok=True)
    with args.attachments_output.open('w', newline='', encoding='utf-8') as stream:
        writer = csv.DictWriter(stream, fieldnames=['id','name','slot','value','weapons'], lineterminator='\n')
        writer.writeheader()
        writer.writerows(sorted(rows, key=lambda row: row['id']))

if args.weapons_output:
    weapon_data = {}
    for e, parents in events(p[6]):
        for a in e[6]:
            if len(a) <= 5 or a[0] != 180 or a[1] != 69 or a[5][0] != [1,[2,'Mag_reload']]:
                continue
            delay = a[5][1][1][1]
            ident = None
            for node in parents+(e,):
                candidates = {types[c[0]] for c in node[5]
                              if c[0] in types and 151 <= types[c[0]] <= 187}
                if len(candidates) == 1:
                    ident = next(iter(candidates))
            if delay[0] == 18:
                _, condition, yes, no = delay
                ident = types[condition[1][1]]
                record = {'reload':literal(no), 'belt_reload':literal(yes),
                          'belt_required':literal(condition[2])}
            else:
                record = {'reload':literal(delay), 'belt_reload':literal(delay), 'belt_required':0}
            if ident is None or ident in weapon_data and weapon_data[ident] != record:
                raise ValueError(f'Ambiguous original reload definition: {ident}')
            weapon_data[ident] = record

    for e, parents in events(p[6]):
        functions = [c[9][0][1][1] for node in parents+(e,) for c in node[5]
                     if c[0] == 180 and c[1] == 40 and len(c)>9]
        if not any(f in ['set_wpn_dispersion_f','set_wpn_dispersion_p'] for f in functions):
            continue
        ident = None
        for node in parents+(e,):
            for c in node[5]:
                q = compare(c,172)
                if q and q[1] == 0 and (q[0],q[2]) in weapon_modes:
                    ident = weapon_modes[(q[0],q[2])]
        if ident is None:
            continue
        for a in e[6]:
            if len(a)>5 and a[0] == -1 and a[1] == 41 and a[5][0][0] == 11:
                key = a[5][0][1]
                value = literal(a[5][1][1])
                if key.startswith('dispersion_') and value is not None:
                    weapon_data[ident][key] = value
    if set(weapon_data) != set(range(151,188)) or any('dispersion_default' not in row for row in weapon_data.values()):
        raise ValueError('The reference must define all 37 weapons')
    args.weapons_output.parent.mkdir(parents=True, exist_ok=True)
    args.weapons_output.write_text(json.dumps(weapon_data, indent=2)+'\n', encoding='utf-8')

if args.ballistics_output:
    # Bullets are spawned at the speed stored in their Original instance.
    # The Range_destroy event removes ordinary bullets/arrows at 360 source px.
    ballistic_data = {}
    for ident in range(151,188):
        bullet = items[ident]['projectile_type']
        speed = instances[bullet][4][0][0]
        ballistic_data[ident] = {'speed':speed, 'range':360, 'noise':0,
                                 'silenced_noise':0, 'projectile_type':bullet}
    noise_events = set()
    for e, parents in events(fire):
        for a in e[6]:
            if len(a)<=5 or a[0]!=180 or a[1]!=69 or a[5][0]!=[1,[2,'noice']]:
                continue
            selected = set()
            for node in parents+(e,):
                for c in node[5]:
                    q = compare(c,172)
                    if q and q[1]==0 and (q[0],q[2]) in weapon_modes:
                        selected.add(weapon_modes[(q[0],q[2])])
            radius = literal(a[5][1][3][1])
            if len(selected)!=1 or radius is None:
                raise ValueError('Ambiguous Original weapon noise radius')
            ident = selected.pop()
            ballistic_data[ident]['noise'] = radius
            noise_events.add(ident)
    if len(noise_events)!=32:
        raise ValueError('Expected 32 audible weapons and five silent weapons')
    args.ballistics_output.parent.mkdir(parents=True, exist_ok=True)
    args.ballistics_output.write_text(json.dumps(ballistic_data,indent=2)+'\n',encoding='utf-8')

args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_text(json.dumps(items, indent=2, ensure_ascii=False), encoding='utf-8')
print(f'Inspected {len(items)} original item definitions')
