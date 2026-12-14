"""Copy the real PlatformIO images at the offsets reported by ESP-IDF."""
from pathlib import Path
import json, re, shutil

root = Path(__file__).resolve().parents[1]
path = root/'.pio/build/jc3248w535'
dest = root/'web/public/firmware'
dest.mkdir(exist_ok=True, parents=True)
args = json.loads((path/'flasher_args.json').read_text())
assert args['extra_esptool_args']['chip']=='esp32s3'
assert args['flash_settings']['flash_size']=='16MB'
version = re.search('#define VERSION "(.*?)"', (root/'src/config.h').read_text())[1]
parts=[]
for key, name, expect, max_size in [
        ('bootloader','bootloader.bin',0,0x8000),
        ('partition-table','partitions.bin',0x8000,0x1000),
        ('otadata','ota_data_initial.bin',0xe000,0x2000),
        ('app','firmware.bin',0x10000,0x640000)]:
    offset=int(args[key]['offset'],16)
    assert offset==expect
    raw=(path/name).read_bytes()
    assert 0<len(raw)<=max_size
    if key in ('app','bootloader'):
        assert raw[0]==0xe9 and int.from_bytes(raw[12:14],'little')==9
    if key=='app':
        assert (root/'src/scenes.bin').read_bytes() in raw
        assert b'PP1 ' in raw and b'ntp.aliyun.com' in raw
    if key=='partition-table':
        assert raw[:2]==b'\xaaP' and b'storage' in raw
    shutil.copyfile(path/name,dest/name)
    parts.append({'path':name,'offset':offset})
    print(f'{offset:#07x}   {len(raw):7}  {name}')
manifest={'name':'PixelPom','version':version,'new_install_prompt_erase':True,'new_install_improv_wait_time':0,
          'builds':[{'chipFamily':'ESP32-S3','parts':parts}]}
(dest/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
