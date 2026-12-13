// The subtitle tracks and a film's chapters scroll inside a bounded viewport; controls remain fixed.
#include "play.h"
#include "../core/i18n.h"
#include <algorithm>
#include <cmath>

bool PlayView::layout_sub_list() {
  cc_drag_=false;
  cc_scale_=std::min({panel_s(),w_/220.,h_/180.});
  // the menu clear of the bar and of the window's buttons with at least two tracks in view: in a
  // small window at a large size its pixels step down (it covered the bar there)
  {
    const Rect dock=dock_rect();
    const int top=in.fullscreen?0:chrome_room();
    const bool bar=dock.h>0&&(vis_.target>0||vis_.v>0);
    int fixed=0;for(int i=0;i<(int)rows_.size();++i)if(rows_[i].id!=list_row()&&i>0)fixed+=(int)std::lround(row_units(rows_[i]));
    for(double sc=cc_scale_;sc>1;sc-=0.5) {
      const int room=(bar?std::max(dock.y-top,h_-dock.b()):h_-top)-(int)std::lround(12*sc);
      if((24+(panel_==Panel::CC?5:4)+fixed+2*18)*sc<=room) break;
      cc_scale_=std::max(1.0,sc-0.5);
    }
  }
  double s=cc_scale_;
  int width=210;
  for(const auto& row:rows_)if(row.id!=list_row()) {
    int padding=row.k==RK::Stepper?85+(row.tag.empty()?0:text_w(row.tag,1)+4):row.k==RK::Toggle?48:38;
    width=std::max(width,text_w(row.label,1)+padding+(panel_==Panel::Online&&!row.right.empty()?text_w(row.right,1)+12:0));
    // (1.5) the online menu's last line: "legendas do OpenSubtitles.com", the name a link
    if(row.id==R_ONLINE_CREDIT)width=std::max(width,26+text_w(i18n::format(str::online_credit,{{"name",row.label}}),1)+10);
  }
  // (1.5) an online version: its name, then where it came from on the right ("por IA")
  for(const auto& row:rows_)if(row.id==R_ONLINE_PICK)width=std::max(width,text_w(row.label,1)+(row.right.empty()?0:text_w(row.right,1)+12)+38);
  // a chapter: its name, then where it starts (on the right, as the menus show a shortcut)
  for(const auto& row:rows_)if(row.id==R_CHAPTER)width=std::max(width,text_w(row.label,1)+text_w(row.right,1)+50);
  if(big_panel())width=big_width();  // (the one panel's width)
  width=std::min({width,big_panel()?width:300,std::max(1,(int)(w_/s)-16)});pw_=std::lround(width*s);
  cc_first_=1;cc_count_=0;
  for(int i=0;i<(int)rows_.size();++i)if(rows_[i].id==list_row()) {if(!cc_count_)cc_first_=i;++cc_count_;}
  cc_row_h_=std::max(1,(int)std::lround(18*s));
  double footer=(panel_==Panel::CC?5:4)*s;  // (16/11: as much air under the last line as above the first)
  for(int i=cc_first_+cc_count_;i<(int)rows_.size();++i)footer+=row_units(rows_[i])*s;
  // (1.4.2) at most kListRows in view, the rest scrolls: in full screen a film with 32 subtitles
  // made the menu almost as tall as the screen (Biel, 24/11)
  // (1.5) rows between the title and the list (the online menu's "automático", its rule, its
  // "procurando") stay above the list, fixed, as the title does
  double header=24*s;
  if(cc_count_)for(int i=1;i<cc_first_;++i)header+=row_units(rows_[i])*s;
  double natural=header+std::min(cc_count_,list_rows_max())*cc_row_h_+footer;
  Rect dock=dock_rect();
  const int top=in.fullscreen?0:chrome_room();
  int room=std::max(dock.y-top,h_-dock.b())-12*s;
  int available=room>=std::min(150.0,natural/s)*s?room:h_-top-16*s;
  // (1.5, QA) a long list (a Blu-ray's 14 subtitles) stays above the bar while two of its rows fit
  // there, scrolling, as the online menu does: at "maior" in a film's window on Full HD it went
  // over the bar, its own CC button under it
  if(cc_count_>2&&available>room&&room>=header+footer+2*cc_row_h_)available=room;
  // (1.5) the online menu holds more fixed rows than the others: where its list still has two rows
  // above the bar, it stays above the bar (its list shorter), never over it; where it hasn't (a
  // window of a few hundred pixels), it is laid out as the other menus, its rows smaller
  if(panel_==Panel::Online) {
    if(room<header+footer+std::min(2,std::max(1,cc_count_))*cc_row_h_) {online_list_=false;cc_scroll_.snap(0);return false;}
    available=room;
  }
  // (rounded up: a row still opening left a fraction of a pixel short, and a scrollbar flashed)
  ph_=std::max(1,(int)std::min(std::ceil(natural-1e-6),(double)available));
  cc_viewport_={2*s,header,pw_-4*s,std::max(0.,ph_-header-footer)};
  if(!rows_.empty()) {rows_[0].r={2*s,4*s,pw_-4*s,20*s};rows_[0].parts.clear();}
  if(cc_count_) {
    double py=24*s;
    for(int i=1;i<cc_first_;++i) {auto& row=rows_[i];const double rh=row_units(row);row.r={2*s,py,pw_-4*s,rh*s};row.parts.clear();py+=rh*s;}
  }
  for(int i=0;i<cc_count_;++i) {
    auto& row=rows_[cc_first_+i];row.r={0,i*cc_row_h_,cc_viewport_.w,cc_row_h_};row.parts.clear();
    const int right=row.right.empty()?0:text_w(row.right,s)+(int)(10*s);
    row.display_label=fit_end(row.label,std::max(0,row.r.w-(int)(38*s)-right),s);
  }
  double y=cc_viewport_.b();
  for(int i=cc_first_+cc_count_;i<(int)rows_.size();++i) {
    auto& row=rows_[i];double rh=row_units(row);
    row.r={2*s,y,pw_-4*s,rh*s};row.parts.clear();
    if(row.k==RK::Stepper) {
      int plus=row.r.r()-(int)std::lround(5*s)-(int)std::lround(7*s);  // (16/11: its plus ends with the switch and the arrows above)
      int minus=plus-3*s-text_w("+0.0s",s)-12*s;
      row.parts={{minus,y,9*s,row.r.h},{plus,y,9*s,row.r.h}};
      // (24/11, Biel) the way back to zero: a small arrow just before the minus, once the delay
      // moved (no row of its own under it); it fades in when it comes
      if(row.id==R_DELAY) {
        const bool moved=std::fabs(in.sub_delay)>0.0005;
        if(moved&&!reset_shown_)reset_t0_=last_now_;
        reset_shown_=moved;
        if(moved)row.parts.push_back({minus-(int)std::lround(14*s),y,(int)std::lround(11*s),(int)std::lround(18*s)});  // (a little apart from the minus: not read as one sign)
      }
    }
    y+=rh*s;
  }
  cc_scroll_.target=std::clamp(cc_scroll_.target,0.,cc_scroll_max());
  cc_scroll_.x=std::clamp(cc_scroll_.x,0.,cc_scroll_max());
  sub_scrollbar();panel_dirty_=true;
  return true;
}
double PlayView::cc_scroll_max() const { return std::max(0,cc_count_*cc_row_h_-cc_viewport_.h); }
void PlayView::sub_scrollbar() {
  cc_bar_={cc_viewport_.r()-5*cc_scale_,cc_viewport_.y+2*cc_scale_,3*cc_scale_,std::max(0.,cc_viewport_.h-4*cc_scale_)};
  if(cc_scroll_max()<=0||!cc_count_) {cc_thumb_={};return;}
  double height=std::min((double)cc_bar_.h,std::max(12*cc_scale_,(double)cc_bar_.h*cc_viewport_.h/(cc_count_*cc_row_h_)));
  cc_thumb_={cc_bar_.x,cc_bar_.y+(cc_bar_.h-height)*clamp01(cc_scroll_.x/cc_scroll_max()),cc_bar_.w,height};
}
void PlayView::sub_ensure_visible(int row,bool instant) {
  int i=row-cc_first_;if(i<0||i>=cc_count_)return;
  double top=i*cc_row_h_,bottom=top+cc_row_h_;
  if(top<cc_scroll_.target)cc_scroll_.target=top;
  else if(bottom>cc_scroll_.target+cc_viewport_.h)cc_scroll_.target=bottom-cc_viewport_.h;
  cc_scroll_.target=std::clamp(cc_scroll_.target,0.,cc_scroll_max());
  if(instant)cc_scroll_.snap(cc_scroll_.target);
  sub_scrollbar();panel_dirty_=true;
}
void PlayView::render_sub_list() {
  if(!cc_count_||cc_viewport_.h<=0)return;
  const auto& p=P();double s=cc_scale_;
  cc_list_.resize(cc_viewport_.w,cc_viewport_.h);
  int first=std::max(0,(int)(cc_scroll_.x/cc_row_h_));
  int last=std::min(cc_count_,(int)((cc_scroll_.x+cc_viewport_.h)/cc_row_h_)+1);
  for(int n=first;n<last;++n) {
    int i=cc_first_+n;const auto& row=rows_[i];
    Rect box{0,n*cc_row_h_-cc_scroll_.x,cc_list_.w-(cc_scroll_max()>0?9:1)*s,cc_row_h_};
    double hover=i<(int)phov_.size()?ease_out(phov_[i]):0;
    if(hover>0)cc_list_.cornered(box,s,p.hover,hover);
    if(row.checked)action_icon(cc_list_,"check",{3*s,box.y,12*s,box.h},s,row.enabled?p.fg:p.faint);
    text(cc_list_,row.display_label,23*s,box.y+(box.h-12*s)/2+s,s,
         row.enabled?p.fg:p.faint);  // labels white, unavailable dark grey
    if(!row.right.empty())text(cc_list_,row.right,box.r()-6*s-text_w(row.right,s),box.y+(box.h-12*s)/2+s,s,row.enabled?p.dim:p.faint);  // values grey
  }
  panel_base_.blit(cc_list_,cc_viewport_.x,cc_viewport_.y);
  if(cc_thumb_.h) {panel_base_.fill(cc_bar_,p.edge);panel_base_.fill(cc_thumb_,cc_drag_?p.fg:p.dim);}
}
