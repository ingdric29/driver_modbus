"""Shared isolated SQL profile for independent read/history cadence and migration."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time


def setup(mbport, legacy):
    text = f"""
UPDATE tbregistros SET periodo=30;
UPDATE qrytablacom SET periodo=30;
CREATE TABLE instant_audit(id BIGINT AUTO_INCREMENT PRIMARY KEY, t DATETIME(6),device TEXT,tag TEXT);
CREATE TRIGGER audit_insert AFTER INSERT ON tbinstantaneos FOR EACH ROW INSERT INTO instant_audit VALUES(NULL,NOW(6),NEW.nombredispositivo,NEW.tag);
CREATE TRIGGER audit_update AFTER UPDATE ON tbinstantaneos FOR EACH ROW INSERT INTO instant_audit VALUES(NULL,NOW(6),NEW.nombredispositivo,NEW.tag);
"""
    if legacy:
        text += "UPDATE tbregistros SET periodo=1 WHERE tag='dword';"
    if not legacy:
        text += f"""
ALTER TABLE tbregistros ADD periodo_lectura DECIMAL(10,3) NULL DEFAULT NULL;
ALTER TABLE qrytablacom ADD periodo_lectura DECIMAL(10,3) NULL DEFAULT NULL;
UPDATE tbregistros SET periodo=0.1 WHERE tag='dword';
UPDATE tbregistros SET periodo=0.6,periodo_lectura=0.120 WHERE tag='real';
UPDATE qrytablacom SET periodo=0.8;
INSERT INTO qrytablacom (id,registro,tag,puerto,periodo,periodo_lectura) VALUES
(2,1,'override',{mbport},0.1,0.250),
(3,2,'slow',{mbport},0.1,1.500);
INSERT INTO qrytablacom (id,registro,tag,puerto,periodo,solocambios,registrable) VALUES
(4,3,'change-only',{mbport},0.2,1,1),
(5,4,'not-history',{mbport},0.2,0,0);
"""
    return text


def migration_test(base, sql, env, dbport, root):
    schema = 'sampling_migration_fixture'
    sql(f"""
CREATE DATABASE {schema}; USE {schema};
CREATE TABLE tbregistros(id INT PRIMARY KEY,modelo VARCHAR(20),tag VARCHAR(20),periodo FLOAT);
INSERT INTO tbregistros VALUES(1,'m','one',30),(2,'m','two',10);
CREATE TABLE tbdispositivos(id INT,modelo VARCHAR(20),habilitar INT);
INSERT INTO tbdispositivos VALUES(1,'m',1),(2,'m',0);
CREATE TABLE tbcambios(id INT,cont_tbregistros INT,tiempo_tbregistros DATETIME);
INSERT INTO tbcambios VALUES(1,0,NOW());
CREATE ALGORITHM=UNDEFINED SQL SECURITY DEFINER VIEW qrytablacom AS
SELECT d.id AS id,r.tag AS tag,r.periodo AS periodo FROM tbdispositivos d
JOIN tbregistros r ON d.modelo=r.modelo WHERE d.habilitar=1 ORDER BY d.id,r.id;
""")
    original = sql('USE '+schema+'; SELECT GROUP_CONCAT(CONCAT(id,tag,periodo)) FROM qrytablacom')
    command = [sys.executable, str(root/'tools/migrate-sampling-period.py'), '--database', schema,
               '--host', '127.0.0.1', '--port', str(dbport), '--user', 'root',
               '--backup-root', str(base/'backups')]
    subprocess.run(command, check=True, env=env, stdout=subprocess.PIPE)
    backup = next((base/'backups').iterdir())
    assert sql('USE '+schema+'; SELECT GROUP_CONCAT(CONCAT(id,tag,periodo)) FROM qrytablacom') == original
    assert sql('USE '+schema+'; SELECT COUNT(*) FROM tbregistros WHERE periodo_lectura IS NOT NULL') == '0'
    assert sql('USE '+schema+'; SELECT COUNT(*) FROM qrytablacom') == '2'
    assert sql('USE '+schema+'; SELECT cont_tbregistros FROM tbcambios') == '1'
    for line in (backup/'SHA256SUMS').read_text().splitlines():
        digest, name = line.split('  ',1)
        assert hashlib.sha256((backup/name).read_bytes()).hexdigest() == digest
        assert (backup/name).stat().st_mode & 0o077 == 0
    assert (backup/'tbregistros.sql').stat().st_size > 0
    sql('USE '+schema+'; UPDATE tbregistros SET periodo_lectura=.25 WHERE id=1')
    subprocess.run(command, check=True, env=env, stdout=subprocess.PIPE)
    assert sql('USE '+schema+'; SELECT periodo_lectura FROM tbregistros WHERE id=1') == '0.250'
    assert sql('USE '+schema+'; SELECT cont_tbregistros FROM tbcambios') == '1'
    sql('USE '+schema+'; '+(backup/'qrytablacom.restore.sql').read_text())
    assert sql("SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA='"+schema+"' AND TABLE_NAME='qrytablacom' AND COLUMN_NAME='periodo_lectura'") == '0'
    print('PASS sampling migration: real view preserves filters/security/projection, private dump + verified hashes, NULL defaults, idempotence, existing override and view rollback')


def run(base, sql, until, prefix, peer, driver, viewer, binary, env, legacy):
    def count(table, device, tag):
        return int(sql(prefix+f"SELECT COUNT(*) FROM {table} WHERE "+
                       (f"device='{device}'" if table=='instant_audit' else f"nombredispositivo='{device}'")+
                       f" AND tag='{tag}'"))
    def snapshot():
        return viewer.fetch(base/'.runtime/automonitor.sock')
    def tag(device,name):
        return next(t for d in snapshot()['devices'] if d['name']==device for t in d['tags'] if t['name']==name)
    until(lambda: count('instant_audit','Siemens_S7_1200','dword')>=3 and count('instant_audit','meter','voltage')>=3)
    assert tag('meter','voltage')['read_period_source']=='general'
    assert tag('meter','voltage')['period_s']==.1
    assert tag('Siemens_S7_1200','dword')['read_period_source']=='general'
    if legacy:
        time.sleep(1.1)
        assert count('tbvalores','meter','voltage')==1
        assert count('tbvalores','Siemens_S7_1200','dword')==1
        assert count('instant_audit','meter','voltage')>=6
        assert count('instant_audit','Siemens_S7_1200','dword')>=6
        assert tag('meter','voltage')['history_period_s']==30
        assert tag('Siemens_S7_1200','dword')['history_period_s']==5
        until(lambda: count('tbvalores','Siemens_S7_1200','dword')>=2,7)
        assert count('tbvalores','meter','voltage')==1
        print('PASS sampling on legacy schema: absent columns + general cadence, 30s history remains separate')
    else:
        assert tag('meter','override')['read_period_source']=='tag'
        assert tag('meter','override')['period_s']==.25
        assert tag('Siemens_S7_1200','real')['period_s']==.12
        assert abs(tag('Siemens_S7_1200','real')['history_period_s']-.6)<1e-6
        assert tag('Siemens_S7_1200','dword')['history_period_s']==.5
        assert tag('meter','override')['history_period_s']==.5
        assert count('tbvalores','Siemens_S7_1200','bool')==0
        assert count('tbvalores','Siemens_S7_1200','real')==1
        before = {(table,device): count(table,device,name) for table in ('instant_audit','tbvalores')
                  for device,name in [('meter','voltage'),('Siemens_S7_1200','dword')]}
        time.sleep(1.8)
        for device,name in [('meter','voltage'),('Siemens_S7_1200','dword')]:
            instant = count('instant_audit',device,name)-before['instant_audit',device]
            historical = count('tbvalores',device,name)-before['tbvalores',device]
            assert instant>=7 and historical<=5, (device,instant,historical)
        assert count('tbvalores','Siemens_S7_1200','real')==1
        assert count('tbvalores','meter','change-only')==1
        assert count('tbvalores','meter','not-history')==0
        assert count('instant_audit','meter','not-history')>=5
        until(lambda: count('instant_audit','meter','slow')>=3)
        gap=sql(prefix+"SELECT MIN(gap) FROM (SELECT TIMESTAMPDIFF(MICROSECOND,LAG(t) OVER(ORDER BY id),t) AS gap FROM instant_audit WHERE device='meter' AND tag='slow') q")
        assert float(gap)>1000000, gap  # No replay of an old sample every writer iteration.
        assert count('tbvalores','meter','slow')<=count('instant_audit','meter','slow')
        peer.stdin.write('v\n');peer.stdin.flush()
        until(lambda: sql(prefix+"SELECT valorfloat FROM tbinstantaneos WHERE nombredispositivo='Siemens_S7_1200' AND tag='real'")=='26')
        until(lambda: count('tbvalores','Siemens_S7_1200','real')==2)
        # Reload per-tag overrides without changing the global read cadence.
        generation=snapshot()['generation']
        sql(prefix+"UPDATE tbregistros SET periodo_lectura=.3 WHERE tag='real'; "
            "UPDATE qrytablacom SET periodo_lectura=.4 WHERE tag='override'; "
            "UPDATE tbcambios SET cont_tbregistros=cont_tbregistros+1 WHERE id=1")
        until(lambda: snapshot()['generation']>generation and tag('Siemens_S7_1200','real')['period_s']==.3 and tag('meter','override')['period_s']==.4,25)
        peer.stdin.write('x\n');peer.stdin.flush()
        until(lambda: next(d for d in snapshot()['devices'] if d['protocol']=='SIEMENS_S7')['status']!='ONLINE')
        before=count('instant_audit','Siemens_S7_1200','real')
        time.sleep(.4)
        assert count('instant_audit','Siemens_S7_1200','real')==before
        print('PASS independent sampling: NULL/general and per-tag overrides, instantaneous new sequences, history floor, registrable/change-only, stale suppression, two protocols and SQL reload')
    driver.terminate(); assert driver.wait(timeout=12)==0
    # Configuration errors must fail before starting acquisition.
    config=base/'configdb.cfg'
    if not legacy:
        for table, condition in [('qrytablacom', "tag='override'"), ('tbregistros', "tag='real'")]:
            sql(prefix+f"UPDATE {table} SET periodo_lectura=0 WHERE {condition}")
            invalid=subprocess.run([str(binary)],cwd=base/'run',env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=10)
            assert invalid.returncode!=0 and b'periodo_lectura' in invalid.stdout
            sql(prefix+f"UPDATE {table} SET periodo_lectura=NULL WHERE {condition}")
        print('PASS invalid explicit SQL overrides rejected for both Modbus and Siemens')
    config.write_text(config.read_text().replace('periodo_lectura_general=0.1','periodo_lectura_general=0'))
    failed=subprocess.run([str(binary)],cwd=base/'run',env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=8)
    assert failed.returncode!=0 and b'Invalid periodo_lectura_general' in failed.stdout
    print('PASS invalid general cadence fails clearly before acquisition')
