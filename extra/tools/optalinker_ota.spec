# -*- mode: python ; coding: utf-8 -*-
#
# PyInstaller build of OptaLinker OTA tool for Windows:
#   pyinstaller --noconfirm extra/tools/optalinker_ota.spec
#
# One folder (no self-extracting single file, less antivirus false positives, faster start)
# with both executables sharing the same Python runtime:
#   dist/OptaLinkerOta/optalinker-ota-gui.exe  (window)
#   dist/OptaLinkerOta/optalinker-ota.exe      (command line)
#   dist/OptaLinkerOta/_internal/

import os
import re

from PyInstaller.utils.win32.versioninfo import (
    FixedFileInfo, StringFileInfo, StringStruct, StringTable, VarFileInfo, VarStruct, VSVersionInfo)

TOOLS = os.path.abspath(SPECPATH)
SCRIPT = os.path.join(TOOLS, 'optalinker_ota.py')

with open(SCRIPT, encoding='utf-8') as f:
    VERSION = re.search(r'^TOOL_VERSION = "([\d.]+)"', f.read(), re.M).group(1)
NUMBERS = tuple((list(map(int, VERSION.split('.'))) + [0, 0, 0, 0])[:4])


def version_file(name, description):
    """Write Windows version resource of an executable, return its path."""
    info = VSVersionInfo(
        ffi=FixedFileInfo(filevers=NUMBERS, prodvers=NUMBERS, mask=0x3F, flags=0x0, OS=0x40004,
                          fileType=0x1, subtype=0x0, date=(0, 0)),
        kids=[
            StringFileInfo([StringTable('040904B0', [
                StringStruct('CompanyName', 'JcDenis'),
                StringStruct('FileDescription', description),
                StringStruct('FileVersion', VERSION),
                StringStruct('InternalName', name),
                StringStruct('LegalCopyright', 'CERN-OHL-P-2.0, https://github.com/JcDenis/OptaLinker'),
                StringStruct('OriginalFilename', name + '.exe'),
                StringStruct('ProductName', 'OptaLinker OTA tool'),
                StringStruct('ProductVersion', VERSION),
            ])]),
            VarFileInfo([VarStruct('Translation', [0x0409, 1200])]),
        ])
    os.makedirs(workpath, exist_ok=True)
    path = os.path.join(workpath, name + '-version.txt')
    with open(path, 'w', encoding='utf-8') as f:
        f.write(str(info))
    return path


a = Analysis([SCRIPT], pathex=[TOOLS], excludes=['unittest', 'pydoc', 'doctest'])
pyz = PYZ(a.pure)

gui = EXE(pyz, a.scripts, [], exclude_binaries=True, name='optalinker-ota-gui',
          console=False, upx=False, version=version_file('optalinker-ota-gui', 'OptaLinker OTA tool (window)'))
cli = EXE(pyz, a.scripts, [], exclude_binaries=True, name='optalinker-ota',
          console=True, upx=False, version=version_file('optalinker-ota', 'OptaLinker OTA tool (command line)'))

coll = COLLECT(gui, cli, a.binaries, a.datas, upx=False, name='OptaLinkerOta')
