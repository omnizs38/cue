#include <fstream>
#include <sstream>
#include "../src/core/i18n.h"
#include "../src/core/media_info.h"
#define private public
#include "../src/ui/play.h"
#undef private
#include <cassert>
#include <cstdio>
#include <limits>

static std::string value(const InfoFields& fields,const std::string& name) {
  for(auto& p:fields)if(p.first==name)return p.second;
  return {};
}
static void settle(PlayView& p,double& t) {for(int i=0;i<45;++i){t+=1./60;p.tick(t,1./60);}}
int main() {
  i18n::set_language(i18n::Lang::PtBR);  // these checks pin the Portuguese reference wording
  MediaDetails info;info.name="vídeo de exemplo.mp4";info.bytes=1250000000;info.duration=125;
  info.container="mov,mp4,m4a,3gp,3g2,mj2";info.width=1920;info.height=1080;info.fps=29.97002997;
  info.video_codec="h264";info.audio_codec="aac";info.channels=2;info.sample_rate=44100;
  auto fields=media_info_fields(info);
  assert(fields.size()==10 && value(fields,"tamanho")=="1,25 GB");
  assert(value(fields,"resolução")=="1920 × 1080" && value(fields,"FPS")=="29,97");
  assert(value(fields,"duração")=="02:05" && value(fields,"frequência")=="44,1 kHz");
  info.audio_only=true;
  auto audio=media_info_fields(info);
  assert(audio.size()==7 && value(audio,"resolução").empty() && value(audio,"vídeo").empty());
  info.bytes=-1;info.sample_rate=std::numeric_limits<double>::quiet_NaN();
  auto missing=media_info_fields(info);
  assert(value(missing,"tamanho")=="indisponível" && value(missing,"frequência")=="indisponível");
  // (1.5, 8/12) the card: the name without its extension, the words at a glance, a line each
  {
    MediaDetails j;j.name="Jane Remover - Census Designated.mp4";j.bytes=527830000;j.duration=362;
    j.container="mov,mp4,m4a,3gp,3g2,mj2";j.width=3840;j.height=2160;j.fps=24;j.video_codec="vp9";
    j.audio_codec="aac";j.audio_layout="stereo";j.channels=2;j.sample_rate=44100;
    FileCard c=media_info_card(j);
    assert(c.name=="Jane Remover - Census Designated");
    assert((c.badges==std::vector<std::string>{"4K","24 fps","estéreo"}));
    assert(c.lines.size()==4 && c.lines[0].label=="imagem" && c.lines[0].value=="3840 × 2160 · VP9" && std::string(c.lines[0].icon)=="k-image");
    assert(c.lines[1].label=="som" && c.lines[1].value=="AAC · 44,1 kHz");
    assert(c.lines[2].label=="arquivo" && c.lines[2].value=="MP4 · 527,8 MB");
    assert(c.lines[3].label=="duração" && c.lines[3].value=="06:02" && std::string(c.lines[3].icon)=="clock");
    // HDR, a film's 23,976 and 5.1 (its "(side)" unsaid), Dolby's names, MKV from the name
    MediaDetails f;f.name="Viagem ao fim da noite (2024).mkv";f.bytes=14236000000.0;f.duration=9960;f.container="matroska,webm";
    f.width=3840;f.height=1600;f.fps=23.976;f.video_codec="hevc";f.gamma="pq";f.audio_codec="eac3";f.audio_layout="5.1(side)";f.sample_rate=48000;
    c=media_info_card(f);
    assert(c.name=="Viagem ao fim da noite (2024)");
    assert((c.badges==std::vector<std::string>{"4K","HDR","23,98 fps","5.1"}));
    assert(c.lines[0].value=="3840 × 1600 · HEVC" && c.lines[1].value=="Dolby Digital Plus · 48 kHz" && c.lines[2].value=="MKV · 14,2 GB" && c.lines[3].value=="2:46:00");
    f.gamma="bt.1886";f.name="clip.webm";f.width=1080;f.height=1920;f.fps=30;f.audio_codec="opus";f.audio_layout="stereo";
    c=media_info_card(f);
    assert(c.name=="clip" && c.badges[0]=="Full HD" && c.badges[1]=="30 fps" && c.lines[2].value.rfind("WebM",0)==0 && c.lines[1].value=="Opus · 48 kHz");
    // a song: "sem perdas" first, no picture, its format not said twice
    MediaDetails s;s.name="03 - Manhã de domingo.flac";s.bytes=32400000;s.duration=238;s.audio_only=true;s.container="flac";
    s.audio_codec="flac";s.audio_layout="stereo";s.channels=2;s.sample_rate=44100;
    c=media_info_card(s);
    assert(c.name=="03 - Manhã de domingo" && (c.badges==std::vector<std::string>{"sem perdas","estéreo"}));
    assert(c.lines.size()==3 && c.lines[0].label=="som" && c.lines[0].value=="FLAC · 44,1 kHz" && c.lines[1].value=="32,4 MB");
    s.name="faixa.mp3";s.audio_codec="mp3float";s.container="mp3";
    c=media_info_card(s);
    assert((c.badges==std::vector<std::string>{"estéreo"}) && c.lines[0].value=="MP3 · 44,1 kHz" && c.lines[1].value=="32,4 MB");
    // nothing known: nothing made up (no class, no size, no rate)
    MediaDetails n;n.name="sem nada";
    c=media_info_card(n);
    assert(c.name=="sem nada" && c.badges.empty() && c.lines.size()==1 && c.lines[0].label=="som");
    // the classes
    assert(picture_class(1280,720)=="HD" && picture_class(1920,800)=="Full HD" && picture_class(2560,1440)=="1440p");
    assert(picture_class(720,480)=="SD" && picture_class(7680,4320)=="8K" && picture_class(0,0).empty());
  }
  for(bool card:{false,true})for(bool sound:{false,true})for(double scale:{1.,1.5,2.,2.5,3.,4.})for(int width:{240,320,480,640}) {
    PlayView p;int w=(int)(width*scale),h=(int)(std::max(180,width*9/16)*scale);double t=1;
    p.in.audio_only=sound;p.in.dur=125;p.resize(w,h,scale);p.reset(t);settle(p,t);p.take_actions();
    // First right-click option opens metadata, never pausing or seeking the file.
    p.right_click(w/2,h/2,t);p.key("down",false,false,t);p.key("enter",false,false,t);
    auto acts=p.take_actions();assert(acts.size()==1 && acts[0].a==PA::FileInfo);
    p.in.file_info=sound?audio:fields;
    if(card){MediaDetails m=info;m.audio_only=sound;m.bytes=1250000000;m.sample_rate=44100;m.gamma="pq";p.in.file_card=media_info_card(m);}
    ++p.in.file_info_revision;p.changed(t);settle(p,t);
    if(card){  // the card's rows: the name, its words, the hairline, a line each
      int badges=0,lines=0;
      for(auto& r:p.rows_){if(r.k==PlayView::RK::Badges)++badges;if(r.k==PlayView::RK::Info&&!r.tag.empty())++lines;}
      assert(badges==1 && lines==(sound?3:4));
    }
    const auto& layer=p.layers[PlayView::L_PANEL];
    assert(layer.visible && layer.x>=0 && layer.y>=0 && layer.x+layer.c.w<=w && layer.y+layer.c.h<=h);
    // the details: in the top-right corner, under the window's buttons (where players keep their
    // information), the big panels' width
    auto placed=[&](const Layer& L,int W){ return W-L.x-L.c.w<=(int)(9*scale); };  // (the window's right edge)
    assert(placed(layer,w));
    if(p.big_panel()&&!p.in.fullscreen) assert(layer.y<=p.chrome_room()+(int)(4*scale)&&layer.y+layer.c.h<p.dock_rect().y);
    auto pixels=layer.c.px;
    p.in.time=50;p.changed(t);settle(p,t);
    assert(layer.c.px==pixels); // clock updates do not redraw/animate metadata content.
    p.key("esc",false,false,t);settle(p,t);assert(!p.panel_open());
    assert(p.take_actions().empty());
    p.open_panel_for_preview(6,t);settle(p,t);p.take_actions();
    p.mouse_down(1,h-1,t);p.mouse_up(1,h-1,t);settle(p,t);
    assert(!p.panel_open() && p.take_actions().empty());
    p.open_panel_for_preview(6,t);settle(p,t);
    int old_x=layer.x;
    p.resize(w+100,h+100,scale);settle(p,t);
    const auto& moved=p.layers[PlayView::L_PANEL];(void)old_x;  // (a larger window: the card may be its full size again; it stays on the right)
    assert(placed(moved,w+100));assert(moved.x+moved.c.w<=w+100);
  }
  {
    // (1.5, 8/12) a video with no sound: "sem som"; a sound turned off: "sem faixa selecionada";
    // not known yet: as before
    MediaDetails m; m.name = "tela.mp4"; m.width = 1920; m.height = 1080; m.video_codec = "h264"; m.container = "mov,mp4,m4a,3gp,3g2,mj2";
    auto sound = [](const FileCard& c) { for (auto& l : c.lines) if (std::string(l.icon) == "k-audio") return l.value; return std::string("?"); };
    m.audio_tracks = 0; assert(sound(media_info_card(m)) == "sem som");
    bool said = false; for (auto& f : media_info_fields(m)) said = said || f.second == "sem som"; assert(said);
    m.audio_tracks = 2; assert(sound(media_info_card(m)) == "sem faixa selecionada");
    m.audio_tracks = -1; assert(sound(media_info_card(m)) == "sem faixa selecionada");
    std::ifstream a("src/win/app.cpp", std::ios::binary); std::stringstream as; as << a.rdbuf();
    const size_t set = as.str().find("info.audio_tracks = (int)play_.in.all_audio.size();"), card = as.str().find("play_.in.file_card = media_info_card(info);");
    assert(set != std::string::npos && card != std::string::npos && set < card);
  }
  std::puts("Metadata: formats, missing values, audio waveform exclusion, right-click route, the one panel's place, dismissal and stable playback passed");
}
