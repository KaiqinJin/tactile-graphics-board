"""PlatformIO post-build export; does not upload or open a serial port."""
Import("env")
def export(source,target,env):
    from pathlib import Path
    import hashlib,json,shutil,subprocess
    root=Path(env.subst('$PROJECT_DIR'));out=root/'firmware';out.mkdir(exist_ok=True)
    build=Path(env.subst('$BUILD_DIR'));name=env.subst('${PROGNAME}')
    for ext in ['elf','bin']:shutil.copy2(build/(name+'.'+ext),out/('firmware.'+ext))
    command=env.subst('$OBJCOPY');exe=shutil.which(command,path=env['ENV'].get('PATH')) or command
    subprocess.run([exe,'-O','ihex',str(build/(name+'.elf')),str(out/'firmware.hex')],check=True)
    sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
    files=[root/'platformio.ini',root/'tools/export_firmware.py']+list((root/'include').glob('*.h'))+list((root/'src').glob('*.cpp'))
    record={'board':'nucleo_f446re','platform':'ststm32@20.0.0','physical_commissioning_performed':False,
      'sources':{str(p.relative_to(root)).replace('\\','/'):sha(p) for p in files},
      'firmware':{p.name:sha(p) for p in out.iterdir() if p.suffix in ['.hex','.elf','.bin']}}
    (out/'BUILD_INFO.json').write_text(json.dumps(record,indent=2),encoding='utf8')
    print('Exported firmware/firmware.bin, firmware.hex, firmware.elf and source hashes')
# Export after every successful Build, including a no-op build. Constant-folded
# source edits can leave the binary unchanged; its source manifest must refresh.
release=env.Alias('export_release','$BUILD_DIR/${PROGNAME}.bin',export)
env.AlwaysBuild(release)
env.Alias('buildprog',release)
