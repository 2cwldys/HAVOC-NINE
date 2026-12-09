"""A GIF and an MP4 of the frames that preview.mjs wrote: python make-gif.py <folder of NNN.png> <output without its ending> [frames a second, 15]

One palette for the whole film, so that nothing flickers; ffmpeg must be on the path.
"""
import subprocess
import sys

frames, out = sys.argv[1].rstrip("/\\") + "/%03d.png", sys.argv[2]
fps = sys.argv[3] if len(sys.argv) > 3 else "15"
run = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-threads", "4", "-y", "-framerate", fps, "-i", frames]
subprocess.check_call(run + ["-filter_complex", "split[a][b];[a]palettegen=max_colors=255:stats_mode=full[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle", out + ".gif"])
subprocess.check_call(run + ["-vf", "crop=trunc(iw/2)*2:trunc(ih/2)*2", "-c:v", "libx264", "-crf", "17", "-pix_fmt", "yuv420p", "-movflags", "+faststart", out + ".mp4"])
print(out + ".gif", out + ".mp4")
