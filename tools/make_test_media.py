#!/usr/bin/env python3
"""The media the Windows-only engine tests open (tests/*_engine_test.cpp), made with ffmpeg:
  python3 tools/make_test_media.py <folder>
(rodar-testes-windows.bat, in the release kit, passes them to each test)."""
import base64, os, struct, subprocess, sys
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
def ff(*a):
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", *a], check=True)
P = lambda n: os.path.join(out, n)
# a cover (JPEG, a few KB) for the songs
ff("-f", "lavfi", "-i", "testsrc2=size=300x300:rate=1", "-frames:v", "1", "-q:v", "3", P("cover.jpg"))
cover = open(P("cover.jpg"), "rb").read()
# METADATA_BLOCK_PICTURE: a FLAC picture block, base64, in a Vorbis comment
def picture_block(data):
    mime = b"image/jpeg"; desc = b""
    b = struct.pack(">I", 3) + struct.pack(">I", len(mime)) + mime + struct.pack(">I", len(desc)) + desc
    b += struct.pack(">IIII", 300, 300, 24, 0) + struct.pack(">I", len(data)) + data
    return base64.b64encode(b).decode()
pic = picture_block(cover)
tone = ["-f", "lavfi", "-i", "sine=frequency=440:duration=6:sample_rate=48000", "-f", "lavfi", "-i", "anoisesrc=d=6:c=pink:a=0.05:r=48000",
        "-filter_complex", "[0][1]amix=inputs=2,aformat=channel_layouts=stereo"]
# audio_engine: AUDIO_MP4, AUDIO_OGG, VIDEO_MP4 (320 wide)
ff(*tone, "-c:a", "aac", "-b:a", "128k", P("audio.m4a"))
ff(*tone, "-c:a", "libvorbis", P("audio.ogg"))
ff("-f", "lavfi", "-i", "testsrc2=size=320x180:rate=30:duration=6", "-f", "lavfi", "-i", "sine=frequency=330:duration=6:sample_rate=48000",
   "-c:v", "libx264", "-pix_fmt", "yuv420p", "-g", "30", "-c:a", "aac", "-shortest", P("video.mp4"))
# audio_switch_engine: 24 s, two audio tracks, a long keyframe interval
ff("-f", "lavfi", "-i", "testsrc2=size=640x360:rate=24:duration=24", "-f", "lavfi", "-i", "sine=frequency=300:duration=24:sample_rate=48000",
   "-f", "lavfi", "-i", "sine=frequency=600:duration=24:sample_rate=48000", "-map", "0", "-map", "1", "-map", "2",
   "-c:v", "libx264", "-pix_fmt", "yuv420p", "-g", "240", "-keyint_min", "240", "-sc_threshold", "0", "-c:a", "aac",
   "-metadata:s:a:0", "language=eng", "-metadata:s:a:1", "language=por", P("multitrack.mkv"))
# hdr_engine: the same picture as SDR, HDR10 (PQ, BT.2020, mastering display, MaxCLL) and HLG, SDR white at 203 nits
src = ["-f", "lavfi", "-i", "pal75bars=size=640x360:rate=24:duration=3"]  # flat bars: each row like the one above
ff(*src, "-c:v", "libx265", "-pix_fmt", "yuv420p10le", "-x265-params", "log-level=error:colorprim=bt709:transfer=bt709:colormatrix=bt709",
   "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709", P("sdr.mkv"))
lin = ("scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv,"
       "zscale=t=linear:npl=203,format=gbrpf32le")
ff(*src, "-vf", lin + ",zscale=p=bt2020:t=smpte2084:m=bt2020nc:r=tv:npl=203,format=yuv420p10le", "-c:v", "libx265",
   "-x265-params", "log-level=error:hdr10=1:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:"
   "master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,1):max-cll=1000,400",
   "-color_primaries", "bt2020", "-color_trc", "smpte2084", "-colorspace", "bt2020nc", P("hdr10.mkv"))
ff(*src, "-vf", lin + ",zscale=p=bt2020:t=arib-std-b67:m=bt2020nc:r=tv:npl=203,format=yuv420p10le", "-c:v", "libx265",
   "-x265-params", "log-level=error:colorprim=bt2020:transfer=arib-std-b67:colormatrix=bt2020nc",
   "-color_primaries", "bt2020", "-color_trc", "arib-std-b67", "-colorspace", "bt2020nc", P("hlg.mkv"))
# ogg_engine: Vorbis, Opus and FLAC-in-Ogg songs with their cover in a Vorbis comment, and a Theora film named .ogg
ff(*tone, "-c:a", "libvorbis", "-metadata", "METADATA_BLOCK_PICTURE=" + pic, "-metadata", "title=Vorbis", P("song-vorbis.ogg"))
ff(*tone, "-c:a", "libopus", "-metadata", "METADATA_BLOCK_PICTURE=" + pic, "-metadata", "title=Opus", P("song.opus"))
ff(*tone, "-c:a", "flac", "-f", "ogg", "-metadata", "METADATA_BLOCK_PICTURE=" + pic, "-metadata", "title=FLAC", P("song-flac.oga"))
ff("-f", "lavfi", "-i", "testsrc2=size=320x180:rate=24:duration=4", "-f", "lavfi", "-i", "sine=frequency=500:duration=4:sample_rate=48000",
   "-c:v", "libtheora", "-q:v", "6", "-c:a", "libvorbis", "-shortest", P("film-theora.ogg"))
# tracks_engine: a film with one audio track, a sound file of the same length, and the film with three chapters
ff("-f", "lavfi", "-i", "testsrc2=size=320x180:rate=24:duration=12", "-f", "lavfi", "-i", "sine=frequency=440:duration=12:sample_rate=48000",
   "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", P("film.mp4"))
ff("-f", "lavfi", "-i", "sine=frequency=880:duration=12:sample_rate=48000", "-c:a", "aac", P("film-dub.m4a"))
open(P("chapters.txt"), "w", encoding="utf-8").write(
    ";FFMETADATA1\n[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=4000\ntitle=Abertura\n"
    "[CHAPTER]\nTIMEBASE=1/1000\nSTART=4000\nEND=8000\ntitle=A travessia\n"
    "[CHAPTER]\nTIMEBASE=1/1000\nSTART=8000\nEND=12000\ntitle=Créditos\n")
for ext in ("mkv", "mp4"):
    ff("-i", P("film.mp4"), "-i", P("chapters.txt"), "-map_metadata", "1", "-map_chapters", "1", "-c", "copy", P("film-chapters." + ext))
os.remove(P("chapters.txt"))
print("media:", ", ".join(sorted(os.listdir(out))))
