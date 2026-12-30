"""Render an excerpt from a distributed replay. Blender 4.5 and FFmpeg are external."""
from pathlib import Path
import argparse,os,subprocess as sp,shutil,sys,json
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
def binary(value):
    p=shutil.which(value)
    if not p:raise SystemExit(f"Missing executable: {value}. Set --blender or --ffmpeg.")
    return p

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--league",choices=["cn","global"],default="cn")
    p.add_argument("--game",type=int,default=481)
    p.add_argument("--start",type=int,default=0)
    p.add_argument("--end",type=int)
    p.add_argument("--frames",type=int)
    p.add_argument("--mode",choices=["check","preview","final","bake"],default="preview")
    p.add_argument("--field-only",action="store_true")
    p.add_argument("--intro",action="store_true")
    p.add_argument("--video",action="store_true")
    p.add_argument("--force",action="store_true")
    p.add_argument("--camera",type=float,nargs=6,metavar=("X","Y","W","PITCH","AZIMUTH","Z"))
    p.add_argument("--device",choices=["CPU","OPTIX"],default="CPU")
    p.add_argument("--blender",default=os.getenv("BLENDER","blender"))
    p.add_argument("--ffmpeg",default=os.getenv("FFMPEG","ffmpeg"))
    a=p.parse_args()
    end=a.start if a.end is None else a.end
    n=a.frames or ((end-a.start)*8+1)
    if a.intro:
        if a.league!="cn" or a.game not in (481,10800) or a.field_only or a.camera:
            p.error("Opening shots: cn 481 and cn 10800 only, with the original camera and cast.")
        n={481:84,10800:80}[a.game]
    elif not 0<=a.start<=end or n<=end-a.start:
        p.error("Check turn range and number of frames.")
    if a.video and a.mode not in ("preview","final"):
        p.error("Video needs preview or final.")
    slug="opening" if a.intro else f"{a.start}-{end}-{n}"
    output=ROOT/"local"/"renderer"/f"{a.league}-{a.game}-{slug}-{a.mode}{'-field' if a.field_only else ''}"
    args=[binary(a.blender),"-b","--factory-startup","--python-exit-code","1","-t","4","-P",str(HERE/"src/play10.py"),"--",
          "--league",a.league,"--game",str(a.game),"--mode",a.mode,"--start",str(a.start),"--end",str(end),
          "--n",str(n),"--device",a.device,"--out",str(output)]
    if a.mode in ("final","bake"):args+=["--width","1920","--samples","7"]
    if a.camera:args+=["--camera",*map(str,a.camera)]
    if a.field_only:args+=["--field-only"]
    if a.intro:args+=["--intro"]
    if a.force:args+=["--force"]
    sp.run(args,check=True)
    record="工程回读.json" if a.mode=="bake" else "场记.json"
    receipt=json.loads((output/record).read_text("utf-8"))
    actual=receipt["frames"] if a.mode=="bake" else len(receipt["records"])
    if n!=actual:raise RuntimeError("Incomplete shot")
    if a.video:
        sp.run([binary(a.ffmpeg),"-hide_banner","-v","error","-nostdin","-y" if a.force else "-n",
                "-framerate","24" if a.intro else "60","-start_number","0","-i",str(output/"%03d.jpg"),
                "-frames:v",str(n),"-an","-c:v","libx264","-crf","16","-pix_fmt","yuv420p",
                "-movflags","+faststart",str(output/"preview.mp4")],check=True)
    print(output)
if __name__=="__main__":main()
