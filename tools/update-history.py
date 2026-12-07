#!/usr/bin/env python3
"""Mantém updates/history.json: as novidades de todas as versões publicadas do Tube360 Ultra.

O app mostra, ao atualizar de uma versão antiga, as novidades de cada versão entre a instalada e a nova.
O arquivo é assinado à parte (tools/sign-updates.py sign updates/history.json) com a mesma chave do app.json;
o app.json fica igual para que as versões antigas continuem lendo o manifesto.

  python tools/update-history.py add updates/app.json      # acrescenta/atualiza a versão do manifesto
  python tools/update-history.py seed <app.json> ...        # cria a partir de manifestos antigos
"""
import json
import re
import sys
from pathlib import Path

HISTORY = Path(__file__).resolve().parent.parent / 'updates' / 'history.json'
LIMIT = 60 * 1024  # o app aceita até 64 KiB; as versões mais antigas saem primeiro


def load():
    if HISTORY.exists():
        data = json.loads(HISTORY.read_text(encoding='utf-8'))
        if data.get('schema') != 1 or data.get('kind') != 'tube360-history':
            sys.exit('history.json com schema inesperado')
        return data['entries']
    return []


def entry(manifest):
    m = json.loads(Path(manifest).read_text(encoding='utf-8'))
    if m.get('kind') != 'tube360-app':
        sys.exit(f'{manifest}: não é um manifesto do app')
    # "Tube360 Ultra 4.4.2: ..." repete a versão que o app já mostra no título do grupo.
    notes = {k: re.sub(r'^Tube360 Ultra [0-9.]+:\s*', '', m['notes'][k]) for k in ('en', 'pt', 'es') if m['notes'].get(k)}
    notes = {k: v[:1].upper() + v[1:] for k, v in notes.items()}
    return dict(build=int(m['build']), version=m['version'], notes=notes)


def save(entries):
    entries = sorted({e['build']: e for e in entries}.values(), key=lambda e: -e['build'])
    while True:
        data = (json.dumps(dict(schema=1, kind='tube360-history', entries=entries), ensure_ascii=False, indent=1) + '\n').encode()
        if len(data) <= LIMIT or len(entries) <= 1:
            break
        entries = entries[:-1]
    HISTORY.parent.mkdir(parents=True, exist_ok=True)
    HISTORY.write_bytes(data)
    print(f'{HISTORY}: {len(entries)} versões, {len(data)} bytes')
    print('Assine: python tools/sign-updates.py --key <chave> sign updates/history.json')


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ('add', 'seed'):
        sys.exit(__doc__)
    new = [entry(p) for p in sys.argv[2:]]
    save((load() if sys.argv[1] == 'add' else []) + new)


if __name__ == '__main__':
    main()
