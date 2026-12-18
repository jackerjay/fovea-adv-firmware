"""Synthetic, freshly signed tested/preview feeds. No network or release keys."""
from pathlib import Path
import base64
import subprocess
import sys
import tempfile

from test_release import Releases, channel

ROOT=Path(__file__).resolve().parents[1]


def run():
    with tempfile.TemporaryDirectory() as tmp:
        dest=Path(tmp)
        program=dest/'ota-check'
        subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror',
                        '-fobjc-arc','-framework','Security','-framework','Foundation',
                        '-Ifirmware/DotADV','tests/air.mm','-o',program],cwd=ROOT,check=True)
        fixture=Releases()
        try:
            fixture.setUp()
            package=fixture.build(21,bytes(range(256))*57)
            signed=fixture.stage(package,name='tested')
            fixture.stage(package,name='preview')
            public=dest/'trusted.der'
            public.write_bytes(fixture.public)
            folder,name,_=channel.paths(signed)
            bad=[fixture.repo/'preview.json']
            def malformed(raw):
                sig=subprocess.check_output(['openssl','dgst','-sha256','-sign',fixture.key],
                                            input=channel.DOMAIN+raw)
                path=dest/f'invalid-{len(bad)}'
                path.write_bytes(b'{"signature":"'+base64.b64encode(sig)+b'","signed":'+raw+b'}\n')
                bad.append(path)
            for change in [
                dict(channel='preview'),dict(schema=2),dict(protocol=0),
                dict(board='Other'),dict(layout='wrong'),dict(keyID='0'*16),
                dict(build=2**32),dict(build=0),dict(version="0.5.22"),
                dict(version="0.5.256",package="Fovea-ADV-0.5.256.fadv"),
                dict(package='../escaped'),dict(size=256),dict(size=0x330001),
                dict(zipSize=0),dict(extra=1),dict(sha256='unknown')
            ]:
                malformed(channel.canonical({**signed,**change}))
            raw=channel.canonical(signed)
            malformed(raw.replace(b'"build":21',b'"build":20,"build":21'))
            malformed(raw.replace(b'"build":21',b'"build":021'))
            tampered=dest/'tampered'
            tampered.write_bytes((fixture.repo/'tested.json').read_bytes().replace(b'"build":21',b'"build":22'))
            bad.append(tampered)
            subprocess.run([program,public,fixture.repo/'tested.json',package,f'{folder}/{name}',*bad],check=True)
            print(f'PASS {len(bad)} channel rejections including correctly signed wrong targets')
        finally:
            fixture.doCleanups()
        if len(sys.argv)>1:
            repo=Path(sys.argv[1])
            public=Path(sys.argv[2])
            record=channel.check(repo,'tested',public.read_bytes())
            folder,name,_=channel.paths(record)
            subprocess.run([program,public,repo/'tested.json',repo/folder/name,
                            f'{folder}/{name}',repo/'preview.json'],check=True)


if __name__=='__main__':
    run()
