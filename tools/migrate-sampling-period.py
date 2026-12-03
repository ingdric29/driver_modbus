#!/usr/bin/env python3
"""Back up tbregistros/view, then add nullable read cadence. No driver configuration edits."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


def select_from(sql):
    """Locate the top-level FROM in canonical SHOW CREATE VIEW, skipping quotes/comments."""
    level = 0
    i = 0
    select = False
    boundary = None
    while i < len(sql):
        c = sql[i]
        if c in "'\"`":
            quote = c
            i += 1
            while i < len(sql):
                if sql[i] == '\\':
                    i += 2
                elif sql[i] == quote:
                    i += 1
                    if i < len(sql) and sql[i] == quote:
                        i += 1
                    else:
                        break
                else:
                    i += 1
            else:
                raise ValueError('Unclosed SQL quote')
            continue
        if sql.startswith('/*', i):
            end = sql.find('*/', i + 2)
            if end < 0:
                raise ValueError('Unclosed SQL comment')
            i = end + 2
            continue
        if sql.startswith('-- ', i) or c == '#':
            end = sql.find('\n', i)
            i = len(sql) if end < 0 else end + 1
            continue
        if c == '(':
            level += 1
        elif c == ')':
            level -= 1
        elif c.isalpha() or c == '_':
            token = re.match(r'[A-Za-z_][A-Za-z_0-9]*', sql[i:]).group()
            if level == 0:
                if token.upper() in ('UNION', 'WITH'):
                    raise ValueError('Complex view requires manual migration')
                if token.upper() == 'SELECT':
                    select = True
                if token.upper() == 'FROM' and select and boundary is None:
                    boundary = i
            i += len(token)
            continue
        i += 1
    if boundary is not None and level == 0:
        return boundary
    raise ValueError('Cannot locate the view projection; no schema changes made')


def extend_view(ddl):
    end = select_from(ddl)
    projection = ddl[:end]
    ident = r'(?:`(?:``|[^`])+`|[A-Za-z_][A-Za-z_0-9]*)'
    pattern = rf'({ident})\s*\.\s*`?periodo`?\s+AS\s+`?periodo`?\b'
    # The word boundary must also permit a closing quoted alias.
    matches = re.findall(pattern, projection, flags=re.I)
    if len(matches) != 1:
        raise ValueError('Expected one direct source.periodo AS periodo; review view manually')
    if re.search(r'\bAS\s+`?periodo_lectura`?', projection, re.I):
        raise ValueError('Unexpected existing read-period projection')
    source = matches[0]
    changed = projection.rstrip() + f', {source}.`periodo_lectura` AS `periodo_lectura` ' + ddl[end:]
    return re.sub(r'^CREATE\s+', 'CREATE OR REPLACE ', changed, count=1, flags=re.I)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--database', required=True)
    parser.add_argument('--sudo', action='store_true', help='Run MariaDB tools through sudo (Raspberry local root)')
    parser.add_argument('--host')
    parser.add_argument('--port', type=int)
    parser.add_argument('--user')
    parser.add_argument('--backup-root', type=Path, default=Path.home() / 'respaldos-driver')
    args = parser.parse_args()
    if not re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*', args.database):
        parser.error('Database name must be an SQL identifier')
    os.umask(0o077)
    prefix = ['sudo'] if args.sudo else []
    options = []
    for key in ('host', 'port', 'user'):
        value = getattr(args, key)
        if value is not None:
            options.append(f'--{key}={value}')
    db = '`' + args.database + '`'

    def query(sql):
        result = subprocess.run(prefix + ['mariadb', *options, '--xml', args.database, '-e', sql],
                                check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        root = ET.fromstring(result.stdout)
        return [{f.attrib['name']: f.text for f in row.findall('field')} for row in root.findall('row')]

    def execute(sql):
        subprocess.run(prefix + ['mariadb', *options, args.database], input=sql.encode(),
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    # Preflight before DDL, including a complete candidate view definition.
    rows = query(f'SHOW CREATE VIEW {db}.`qrytablacom`')
    original = rows[0]['Create View']
    charset, collation = rows[0]['character_set_client'], rows[0]['collation_connection']
    for token in (charset, collation):
        if not re.fullmatch(r'[A-Za-z0-9_]+', token):
            raise ValueError('Unexpected view charset/collation')
    names = f'SET NAMES {charset} COLLATE {collation};\n'
    columns = query("SELECT COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE, COLUMN_DEFAULT FROM information_schema.COLUMNS "
                    "WHERE TABLE_SCHEMA=DATABASE() AND TABLE_NAME='tbregistros' AND COLUMN_NAME='periodo_lectura'")
    if columns and (columns[0]['COLUMN_TYPE'].lower() != 'decimal(10,3)' or
                    columns[0]['IS_NULLABLE'] != 'YES' or columns[0]['COLUMN_DEFAULT'] not in (None, 'NULL')):
        raise ValueError('Existing periodo_lectura has a different definition; no changes made')
    in_view = bool(query("SELECT COLUMN_NAME FROM information_schema.COLUMNS WHERE TABLE_SCHEMA=DATABASE() "
                         "AND TABLE_NAME='qrytablacom' AND COLUMN_NAME='periodo_lectura'"))
    if in_view and not columns:
        raise ValueError('View has periodo_lectura without matching base column; review manually')
    candidate = original if in_view else extend_view(original)
    counter = query('SELECT id FROM tbcambios WHERE id=1')
    if len(counter) != 1:
        raise ValueError('Expected tbcambios.id=1; no changes made')
    timestamp = bool(query("SELECT COLUMN_NAME FROM information_schema.COLUMNS WHERE TABLE_SCHEMA=DATABASE() "
                           "AND TABLE_NAME='tbcambios' AND COLUMN_NAME='tiempo_tbregistros'"))
    args.backup_root.mkdir(parents=True, exist_ok=True, mode=0o700)
    backup = Path(tempfile.mkdtemp(prefix='muestreo-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S') + '-',
                                  dir=args.backup_root))
    (backup / 'qrytablacom.original.sql').write_text(names + original + ';\n')
    restore = re.sub(r'^CREATE\s+', 'CREATE OR REPLACE ', original, count=1, flags=re.I)
    (backup / 'qrytablacom.restore.sql').write_text(names + restore + ';\n')
    (backup / 'qrytablacom.proposed.sql').write_text(names + candidate + ';\n')
    with (backup / 'tbregistros.sql').open('wb') as out:
        subprocess.run(prefix + ['mariadb-dump', *options, '--single-transaction', '--hex-blob',
                                 '--triggers', args.database, 'tbregistros'],
                       check=True, stdout=out, stderr=subprocess.PIPE)
    if not (backup / 'tbregistros.sql').stat().st_size:
        raise ValueError('Empty backup; no changes made')
    manifest = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in backup.iterdir() if p.is_file()}
    (backup / 'SHA256SUMS').write_text(''.join(f'{digest}  {name}\n' for name, digest in sorted(manifest.items())))
    print('Respaldo:', backup, flush=True)
    status = dict(database=args.database, column_added=False, view_updated=False, completed=False)
    try:
        if not columns:
            execute('ALTER TABLE tbregistros ADD COLUMN periodo_lectura DECIMAL(10,3) NULL DEFAULT NULL;')
            status['column_added'] = True
        if not in_view:
            execute(names + candidate + ';')
            status['view_updated'] = True
        # Verify capability without fetching values or credentials from the view.
        query('SELECT periodo_lectura FROM qrytablacom LIMIT 0')
        if not columns or not in_view:
            execute('UPDATE tbcambios SET cont_tbregistros=cont_tbregistros+1' +
                    (', tiempo_tbregistros=NOW()' if timestamp else '') + ' WHERE id=1;')
        status['completed'] = True
    except Exception:
        if status['view_updated']:
            execute(names + restore + ';')
        raise
    finally:
        (backup / 'result.json').write_text(json.dumps(status, indent=2) + '\n')
    print('OK: columna y vista disponibles; valores existentes conservados. Configuracion sin modificar.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (ValueError, subprocess.CalledProcessError, ET.ParseError, OSError) as error:
        # Never echo query results, table data or client option files.
        print('ERROR:', type(error).__name__, str(error) if not isinstance(error, subprocess.CalledProcessError)
              else 'Operacion MariaDB fallida; revisar permisos, esquema y respaldo indicado.', file=sys.stderr)
        sys.exit(1)
