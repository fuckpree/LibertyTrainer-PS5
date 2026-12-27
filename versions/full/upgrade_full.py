#!/usr/bin/env python3
"""Upgrade exactly Liberty Trainer v0.1 or v0.2 to the Full Edition."""
from pathlib import Path
import argparse, hashlib, re, subprocess, sys

REV="85fb601a7c10133c43f87ca248d8cdbea8fa4cfe"
SDK="glue/rexglue-sdk-main/"
TITLE=SDK+"gta4-recomp/"
HEADER=SDK+"include/rex/input/ps5/liberty_trainer.h"
FEEDBACK=TITLE+"src/gta4_sony_feedback.cpp"
OVERLAY=TITLE+"src/ps5/game/ps5_overlay.cpp"
VM=TITLE+"generated/gta4_recomp.65.cpp"
GATE=TITLE+"src/liberty_trainer_native.inl"
REGISTRY=TITLE+"src/liberty_trainer_registry.inc"
EXPECTED_V1={
 HEADER:"322f2cdb46e8f21686fb7ce7796a9b9084dd35540c51a4644b8fc400018c6148",
 FEEDBACK:"aae675c8414e70572e814f297c61e20597ef45935848d2cadc5f424756d9af7c",
 OVERLAY:"f712e07a7562c4fdbcdf9a04c440ad2c25dd82810891ecc4df6c60dda5840ba5"}
EXPECTED_V2={
 HEADER:"21f94e70cadff90dabddea1ce2c91a922d175495a3f2da242d041d12de8d0dc2",
 FEEDBACK:"819b252f4b4a477427c0db7920c1afa2c3b2e61f6b36b335366ab0581da8a20f",
 OVERLAY:"a29527714eb5d4e41c014f947c3279ea92b2e071c8806f81ee339dde01a15791"}

def git(root,*a):
    return subprocess.check_output(["git","-C",str(root),*a],text=True).strip()
def once(s,old,new):
    if s.count(old)!=1:raise ValueError("Expected one anchor: "+old[:90])
    return s.replace(old,new,1)
def function(s,name):
    start=s.index("DEFINE_REX_FUNC("+name+") {")
    end=s.find("\nDEFINE_REX_FUNC(",start+1)
    return s[start:] if end<0 else s[start:end]

def registry_pairs(source):
    # Recognize the four-instruction constant-address registration shape
    # emitted by this revision; never guess a partially resolved address.
    comments=re.findall(r"^\t// (.*)$",source,re.M)
    pairs=set()
    for i,insn in enumerate(comments):
        if insn!="bl 0x82845600" or i<4:continue
        regs={}
        for ins in comments[i-4:i]:
            m=re.fullmatch(r"lis r(\d+),(-?\d+)",ins)
            if m:
                regs[int(m[1])]=(int(m[2])<<16)&0xffffffff
                continue
            m=re.fullmatch(r"addi r(\d+),r(\d+),(-?\d+)",ins)
            if m and int(m[2]) in regs:
                regs[int(m[1])]=(regs[int(m[2])]+int(m[3]))&0xffffffff
                continue
            regs={};break
        if 3 in regs and 4 in regs and 0x82000000<=regs[3]<0x82140000 and 0x82140000<=regs[4]<0x82A00000:
            pairs.add((regs[3],regs[4]))
    return pairs

def scan_registry(root):
    pairs=set()
    for p in sorted((root/TITLE/"generated").glob("gta4_recomp.*.cpp")):
        pairs.update(registry_pairs(p.read_text()))
    if len(pairs)<1000:raise ValueError(f"Only {len(pairs)} registration sites resolved; wrong generated source?")
    if (0x8203346C,0x825B4690) not in pairs or (0x82033430,0x825B46E8) not in pairs:
        raise ValueError("Known wanted registration pairs not found")
    print(f"Audited {len(pairs)} exact string/callback registration pairs.")
    return "".join(f"  {{0x{a:08X}u,0x{b:08X}u}},\n" for a,b in sorted(pairs,key=lambda p:(p[1],p[0]))).encode()

def check_vm(vm):
    requirements={
      "sub_82845600":["// mr r31,r3","// mr r30,r4","// bl 0x82846f98","// addi r3,r11,10144","// bl 0x82846948"],
      "sub_82846948":["// lwz r8,4(r31)","// lwz r11,12(r31)","// stwx r30,r7,r11","// stw r29,4(r11)"],
      "sub_82846F98":["// rlwinm r8,r11,10,0,21","// rlwinm r8,r11,26,6,31","// rlwinm r10,r11,15,0,16"],
      "sub_82844200":["// addi r23,r11,10100","// stw r30,8(r23)","// stw r9,176(r1)","// stw r29,180(r1)",
          "// stw r11,184(r1)","// stw r25,188(r1)","// addi r3,r1,176","ctx.lr = 0x82844BA0;"]}
    for name,anchors in requirements.items():
        body=function(vm,name)
        for anchor in anchors:
            if anchor not in body:raise ValueError("VM ABI changed: "+name+" "+anchor)
    print("Verified script VM native registry, current thread and call ABI.")

def transform(raw,version,files,registry):
    s=raw[FEEDBACK].decode()
    if version==2:
        start=s.index("\n#if REX_PLATFORM_PS5\nusing liberty_trainer::WantedAction;")
        end=s.index("struct ControlHistory {",start)
        s=s[:start]+s[end:]
        s=once(s,'''  const bool trainer_ready = trainer_story && snapshot.player.state.active
      && snapshot.player.state.gestures_owned;
  liberty_trainer::menu.Context(trainer_story, trainer_ready,
      snapshot.valid ? snapshot.player.user : 4);
  TrainerWantedPoll(context, base, snapshot, trainer_ready);''',
        '''  liberty_trainer::menu.Context(trainer_story,
      trainer_story && snapshot.player.state.active && snapshot.player.state.gestures_owned,
      snapshot.valid ? snapshot.player.user : 4);''')
    s=once(s,"#include <limits>","#include <limits>\n#include <initializer_list>")
    s=once(s,"struct ControlHistory {",'#include "liberty_trainer_native.inl"\n\nstruct ControlHistory {')
    s=once(s,'''  liberty_trainer::menu.Context(trainer_story,
      trainer_story && snapshot.player.state.active && snapshot.player.state.gestures_owned,
      snapshot.valid ? snapshot.player.user : 4);''',
      '''  const bool trainer_ready = trainer_story && snapshot.player.state.active
      && snapshot.player.state.gestures_owned;
  liberty_trainer::menu.Context(trainer_story, trainer_ready,
      snapshot.valid ? snapshot.player.user : 4);
  if (trainer_ready) liberty_trainer::menu.Observe(snapshot.player.user,
      snapshot.player.state.player_identity, snapshot.player.state.wanted,
      snapshot.player.state.in_vehicle, snapshot.player.state.driver);''')
    s=once(s,"void GTA4_SonyEndPoll(PPCContext& context, uint8_t* base) {",
      '''#if REX_PLATFORM_PS5
void GTA4_TrainerScriptTick(PPCContext& context, uint8_t* base) {
  TrainerScriptPoll(context, base);
}
#endif

void GTA4_SonyEndPoll(PPCContext& context, uint8_t* base) {''')
    o=raw[OVERLAY].decode()
    start=o.index("namespace {\nvoid DrawLibertyTrainer(ImGuiIO& io)")
    end=o.index("void GameOverlay::OnDraw",start)
    o=o[:start]+files["overlay.inc"].decode()+o[end:]
    o=once(o,'#include <rex/input/ps5/liberty_trainer.h>','#include <rex/input/ps5/liberty_trainer.h>\n#include <cstdio>')
    vm=raw[VM].decode()
    check_vm(vm)
    vm=once(vm,'#include "gta4_init.h"\n','#include "gta4_init.h"\n#include <rex/platform.h>\n#if REX_PLATFORM_PS5\nvoid GTA4_TrainerScriptTick(PPCContext&, uint8_t*);\n#endif\n')
    vm=once(vm,'\tctx.lr = 0x82844BA0;\n\tREX_CALL_INDIRECT_FUNC(ctr.u32);',
      '\tctx.lr = 0x82844BA0;\n\tREX_CALL_INDIRECT_FUNC(ctr.u32);\n#if REX_PLATFORM_PS5\n\tGTA4_TrainerScriptTick(ctx, base);\n#endif')
    return {HEADER:files["liberty_trainer.h"],FEEDBACK:s.encode(),OVERLAY:o.encode(),
      VM:vm.encode(),GATE:files["liberty_trainer_native.inl"],REGISTRY:registry}

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("repo",type=Path);ap.add_argument("--apply",action="store_true");args=ap.parse_args()
    root=args.repo.resolve()
    if git(root,"rev-parse","HEAD")!=REV:raise ValueError("Wrong source revision")
    raw={p:(root/p).read_bytes() for p in (*EXPECTED_V1,VM)}
    hashes={p:hashlib.sha256(raw[p]).hexdigest() for p in EXPECTED_V1}
    if hashes==EXPECTED_V1:version=1
    elif hashes==EXPECTED_V2:version=2
    else:raise ValueError("Expected exact Liberty Trainer v0.1 or v0.2 checkout; no modifications made.")
    if git(root,"status","--porcelain","--",VM,GATE,REGISTRY):raise ValueError("VM or new files already modified")
    if any((root/p).exists() for p in (GATE,REGISTRY)):raise ValueError("Registry or native bridge already exists")
    registry=scan_registry(root)
    folder=Path(__file__).parent
    files={n:(folder/n).read_bytes() for n in ("liberty_trainer.h","liberty_trainer_native.inl","overlay.inc")}
    changes=transform(raw,version,files,registry)
    print(f"Verified v0.{version}. Full Edition: {len(changes)} files ready.")
    if not args.apply:print("Check only. Add --apply to write.");return
    written=[]
    try:
        for relative,data in changes.items():
            p=root/relative;tmp=p.with_name(p.name+".liberty-full-tmp")
            if tmp.exists():raise ValueError("Temporary file exists: "+str(tmp))
            try:
                tmp.write_bytes(data);tmp.replace(p);written.append(relative)
            finally:
                if tmp.exists():tmp.unlink()
    except Exception:
        for relative in reversed(written):
            if relative in raw:(root/relative).write_bytes(raw[relative])
            else:(root/relative).unlink(missing_ok=True)
        raise
    print("Applied Full Edition source upgrade. Rebuild required.")
if __name__=="__main__":
    try:main()
    except (OSError,ValueError,subprocess.CalledProcessError) as e:
        print("ERROR:",e,file=sys.stderr);sys.exit(1)
