#include "source.h"
#include "lang.h"
#include "homeapp.h"
#include "account.h"
#include "netcheck.h"
#include "decode.h"
#include "radio_game.h"
#include "web_ui.h"
#include "bg_jpg.h"
#include "stations.h"
#include "cover.h"
#include "yt/log.hpp"
#include "third_party/yyjson/yyjson.h"
#include <curl/curl.h>
#include <mutex>
#include <deque>
#include <map>
#include <memory>
#include <thread>
#include <future>
#include <chrono>
#include <ctime>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <strings.h>
#include <cctype>
#include <algorithm>
#include <set>
#include <random>
static const char *ROOT="/data/vi-ytm";
static std::mutex mutex_;
static std::atomic<unsigned> generation{1};
static std::vector<Track> queue_;
static std::string url_,pending_,saved_track_,title_,name_,state_,error_;
static std::atomic<unsigned> load_gen{0};
static std::string pending_name_;   /* the title the page showed for the playlist it loads (mixes have no title of their own) */
static size_t index_=0,saved_index_=0;
static int volume_=100;
static bool paused_=false,stopped_=true;
/* shuffle: order_ is the play order (indexes into queue_), a shuffled copy of 0..n-1 kept in step with the queue */
static bool shuffle_=false;
/* vi-ytm 1.0.6: endless_ = at the end of the queue, songs YouTube plays after the last one are added (a radio never ends);
   notify_ = a console notification with each new song; history_ = the last songs played (newest first, web page);
   play_frames_ = frames of the current song played so far (also while nobody listens), saved as "pos" every 10 s so a
   restart goes on from the same point (resume_id_ / resume_frames_: the saved song and where). */
static bool endless_=true,notify_=false;
static std::vector<Track> history_;
static std::atomic<unsigned long long> play_frames_{0};
static std::string resume_id_;static unsigned long long resume_frames_=0;
/* vi-ytm 1.0.6: a full radio station recording (GTA Radios tab, stations.h): the song really playing inside it, from
   the video's tracklist and the position (it keeps counting while nobody listens); wheel, web page and notification */
static std::string live_title_,live_artist_;
static std::string cover_;static bool podcast_=false;   /* vi-ytm 2.0: what plays is a podcast (its cover is cover_) */   /* vi-ytm 1.0.6: the loaded playlist's cover (from the page), for the wheel icon */
static double length_s_;      /* vi-ytm 1.0.6: length of the song playing (s, 0 = unknown), for the page's timeline */
/* vi-ytm 1.0.6: the account's playlists (as "My playlists" on the page shows them), for R2 / L2 held on a playlist */
static std::vector<AccountPlaylist> pls_;static std::atomic<bool> pls_busy_{false};static int pl_pick_=-1;
/* a playlist chosen with R2 / L2 held that YouTube won't open (console 2026-12-10: "Flow Pesado", a personal mix, "this
   playlist type is unviewable"): the radio goes on to the next one in the same direction (pl_from_: where to step from) */
static bool loading_;   /* a playlist load until its first page: the old queue is not started meanwhile (its title overwrote "Loading…") */
static std::string pl_try_url_;static int pl_try_idx_=-1,pl_dir_=1,pl_from_=-1,pl_skips_=0;
/* vi-ytm 2.1: the playlists picked on the page for the wheel's held L2 / R2 cycle ("cycle" in settings.json; empty =
   all of the account's, as before). Guarded by mutex_, like pls_. */
static std::set<std::string> cycle_;
static bool cycle_id_ok(const std::string&id){if(id.empty()||id.size()>64)return false;for(char c:id)if(!isalnum((unsigned char)c)&&c!='_'&&c!='-')return false;return true;}
/* the next index in pls_ whose playlist is picked for the cycle, stepping from `from` (-1: the direction's end),
   wrapping round the list; -1 = none picked is in the account's list (then all of them are used, as before). mutex_ held. */
static int cycle_step(int from,int dir){
 int n=(int)pls_.size();if(!n||cycle_.empty())return -1;
 for(int k=0;k<n;k++){int at=dir>0?(from<0?0:from+1)+k:(from<0?n-1:from-1)-k;at=((at%n)+n)%n;
  if(cycle_.count(pls_[at].id))return at;}
 return -1;}
static void playlists_refresh(){if(pls_busy_.exchange(true))return;std::thread([]{std::string e;auto l=account_playlists(e);{std::lock_guard<std::mutex> lock(mutex_);if(!l.empty())pls_=l;}pls_busy_=false;yt::log::line("wheel: %zu playlists of the account%s%s",l.size(),e.empty()?"":": ",e.c_str());}).detach();}
static const StationList *station_of(const std::string &id){for(const auto &st:STATIONS)if(id==st.id)return &st;return nullptr;}
static int station_song_at(const StationList *l,unsigned sec){int k=-1;for(unsigned i=0;i<l->n&&l->songs[i].sec<=sec;i++)k=(int)i;return k;}
/* R2 / L2 on the wheel: the selection and its name change at once, the audio 0.5 s after the last press (switch_at_, steady
   ms; 0 = none). The game crashed when the audio switched at the moment of a press (console 2026-12-04). */
static std::atomic<long long> switch_at_{0};
static long long steady_ms(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
/* vi-ytm 2.1: when YouTube can't be reached by name (an error such as "resolve"), the console's DNS is checked for the
   domains the radio needs (netcheck.h); a block is told on the page (status "net") and with a notification in the game,
   once per new finding. Cleared when a song plays again. */
static NetCheck net_;static std::atomic<bool> net_busy_{false};static std::atomic<long long> net_at_{0};
static std::string net_join(const NetCheck&n){std::string o;for(size_t i=0;i<n.blocked.size();i++){if(i)o+=", ";o+=n.blocked[i];}return o;}
static void net_probe(){
 long long now=steady_ms();if(net_busy_.load()||(net_at_.load()&&now-net_at_.load()<60000))return;if(net_busy_.exchange(true))return;net_at_=now;
 std::thread([]{NetCheck n=net_check();bool tell;{std::lock_guard<std::mutex> lock(mutex_);tell=n.kind!=NetCheck::ok&&(n.kind!=net_.kind||n.blocked!=net_.blocked);net_=n;}
  if(n.kind==NetCheck::dns_blocked){yt::log::line("netcheck: blocked by the DNS: %s",net_join(n).c_str());
   if(tell){std::string m=std::string(L("Miami YTRadio: tu DNS bloquea YouTube (","Miami YTRadio: your DNS is blocking YouTube ("))+net_join(n)+L("). Permítelo en tu lista de bloqueo para que suene la radio.","). Allow it in your blocklist so the radio can play.");radio_notify(m.c_str());}}
  else if(n.kind==NetCheck::offline){yt::log::line("netcheck: no DNS / Internet");if(tell)radio_notify(L("Miami YTRadio: sin Internet: la consola no encuentra YouTube ni otros sitios.","Miami YTRadio: no Internet: the console can't find YouTube or other sites."));}
  else yt::log::line("netcheck: YouTube resolves");
  net_busy_=false;}).detach();
}
static bool net_error(const std::string&e){return e.find("resolve")!=std::string::npos||e.find("connect")!=std::string::npos||e.find("timeout")!=std::string::npos;}
static std::vector<size_t> order_;
static std::mt19937 rng_((unsigned)std::chrono::steady_clock::now().time_since_epoch().count()^(unsigned)getpid());
/* the order starts at the current song, the rest shuffled */
static void reshuffle_locked(){order_.clear();for(size_t i=0;i<queue_.size();i++)if(i!=index_)order_.push_back(i);std::shuffle(order_.begin(),order_.end(),rng_);if(index_<queue_.size())order_.insert(order_.begin(),index_);}
/* songs added at the end of the queue (more pages of the playlist) go to random places after the current song */
static void sync_order_locked(){
 size_t n=queue_.size();if(order_.size()>n){reshuffle_locked();return;}
 for(size_t j=order_.size();j<n;j++){size_t at=0;for(size_t k=0;k<order_.size();k++)if(order_[k]==index_){at=k+1;break;}
  order_.insert(order_.begin()+(long)(at+std::uniform_int_distribution<size_t>(0,order_.size()-at)(rng_)),j);}
}
static size_t step_locked(size_t i,int dir){
 size_t n=queue_.size();if(!n)return 0;if(!shuffle_)return dir>0?(i+1)%n:(i+n-1)%n;
 sync_order_locked();size_t at=0;for(size_t k=0;k<n;k++)if(order_[k]==i){at=k;break;}
 return order_[dir>0?(at+1)%n:(at+n-1)%n];
}
static void wait_ms(int ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}
static std::string quote(const std::string&s){std::string o="\"";const char*h="0123456789abcdef";for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=c;}else if(c<32){o+="\\u00";o+=h[c>>4];o+=h[c&15];}else o+=c;}return o+'"';}
static std::string string_get(yyjson_val *v,const char*k){auto*x=yyjson_obj_get(v,k);const char*s=yyjson_get_str(x);return s?s:"";}
static void save_locked(){std::string s="{\"url\":"+quote(url_)+",\"cover\":"+quote(cover_)+",\"volume\":"+std::to_string(volume_)+",\"index\":"+std::to_string(index_)+",\"track\":"+quote(index_<queue_.size()?queue_[index_].id:std::string())+",\"name\":"+quote(name_)+",\"shuffle\":"+(shuffle_?"true":"false")+",\"endless\":"+(endless_?"true":"false")+",\"notify\":"+(notify_?"true":"false")+",\"pos\":"+std::to_string(play_frames_.load()/48000)+",\"cycle\":["+[&]{std::string c;for(const auto&id:cycle_){if(!c.empty())c+=',';c+=quote(id);}return c;}()+"]}";FILE*f=fopen("/data/vi-ytm/settings.json.tmp","w");if(f){bool ok=fwrite(s.data(),1,s.size(),f)==s.size();if(fflush(f)||fsync(fileno(f)))ok=false;if(fclose(f))ok=false;   /* on disk before the rename: a console crash right after the save left settings.json empty (2026-12-10) */
  if(ok)rename("/data/vi-ytm/settings.json.tmp","/data/vi-ytm/settings.json");}}
static void load_settings(){FILE*f=fopen("/data/vi-ytm/settings.json","r");if(!f)return;char b[4096];size_t n=fread(b,1,sizeof b,f);fclose(f);yyjson_doc*d=yyjson_read(b,n,0);if(!d)return;auto*r=yyjson_doc_get_root(d);pending_=string_get(r,"url");auto*v=yyjson_obj_get(r,"volume");if(yyjson_is_int(v))volume_=std::max(0,std::min(200,(int)yyjson_get_int(v)));radio_volume_shown(volume_);auto*ix=yyjson_obj_get(r,"index");if(yyjson_is_int(ix)&&yyjson_get_int(ix)>=0)saved_index_=(size_t)yyjson_get_int(ix);saved_track_=string_get(r,"track");name_=string_get(r,"name");cover_=string_get(r,"cover");shuffle_=yyjson_get_bool(yyjson_obj_get(r,"shuffle"));radio_shuffle_shown(shuffle_);auto*en=yyjson_obj_get(r,"endless");if(yyjson_is_bool(en))endless_=yyjson_get_bool(en);notify_=yyjson_get_bool(yyjson_obj_get(r,"notify"));
 auto*ps=yyjson_obj_get(r,"pos");if(yyjson_is_int(ps)&&yyjson_get_int(ps)>0&&!saved_track_.empty()){resume_id_=saved_track_;resume_frames_=(unsigned long long)yyjson_get_int(ps)*48000;}
 auto*cy=yyjson_obj_get(r,"cycle");if(cy&&yyjson_is_arr(cy)){cycle_.clear();for(size_t ci=0;ci<yyjson_arr_size(cy);ci++){const char*cid=yyjson_get_str(yyjson_arr_get(cy,ci));if(cid&&cycle_id_ok(cid)&&cycle_.size()<500)cycle_.insert(cid);}}
 yyjson_doc_free(d);radio_station_name(name_.c_str());}
/* a song in memory, or a long recording streaming in pieces (source.h, Remote) */
static bool decode_song(Song &song,const PcmSink &sink,std::string &error,double start_s,double *at){
 if(song.remote){auto r=song.remote;return decode_audio(remote_size(*r),[r](int64_t p,uint8_t *o,int n){return remote_read(*r,p,o,n);},sink,error,start_s,at);}
 return decode_audio(song.bytes,sink,error,start_s,at);
}
/* vi-ytm 1.0.6, GTA stations (stations.h): a tap of R2 / L2 moves between the songs inside the station (st_song_: the song
   to jump to, -1 = none), held it moves between the stations (st_pick_: index in STATIONS, -1 = none). The wheel shows the
   choice at once; it plays 0.5 s after the last press (switch_due), like a song change. */
static int st_song_=-1,st_pick_=-1;
/* shuffle on a GTA station (2026-12-10: it played the songs in order): when a song starts, the next one is picked at
   random; "Up next", the page's next, a tap of R2 and the end of the song go to it. Under mutex_. */
static int st_shuf_next_=-1;static const StationList *st_shuf_st_=nullptr;
static std::vector<int> st_shuf_recent_;   /* songs of the station played lately: not picked again until half of it has played */
static int shuf_rand_other(const StationList *st,int cur){
 if(st_shuf_st_!=st)st_shuf_recent_.clear();
 size_t keep=st->n/2;while(st_shuf_recent_.size()>keep)st_shuf_recent_.erase(st_shuf_recent_.begin());
 std::vector<int> ok;for(int i=0;i<(int)st->n;i++)if(i!=cur&&std::find(st_shuf_recent_.begin(),st_shuf_recent_.end(),i)==st_shuf_recent_.end())ok.push_back(i);
 if(ok.empty()){for(int i=0;i<(int)st->n;i++)if(i!=cur)ok.push_back(i);}
 return ok[std::uniform_int_distribution<size_t>(0,ok.size()-1)(rng_)];}
static void shuf_pick_locked(const StationList *st,int cur){
 if(st_shuf_st_!=st)st_shuf_recent_.clear();
 if(cur>=0&&(st_shuf_recent_.empty()||st_shuf_recent_.back()!=cur))st_shuf_recent_.push_back(cur);
 st_shuf_st_=st;st_shuf_next_=shuffle_&&st&&st->n>1?shuf_rand_other(st,cur):-1;}
static int shuf_next_locked(const StationList *st){return shuffle_&&st&&st_shuf_st_==st?st_shuf_next_:-1;}
static unsigned st_now_sec(){return (unsigned)(play_frames_.load()/48000);}
/* a station loaded from the web page or the wheel starts "live": in the song that would be playing now if it had been
   on the air all along (the clock, modulo the recording's length), like tuning in a real radio */
static void station_live_locked(const StationList *st){
 if(!st||!st->n)return;unsigned len=st->songs[st->n-1].sec+240,at=(unsigned)(time(nullptr)%len);int k=station_song_at(st,at);
 resume_id_=st->id;resume_frames_=(unsigned long long)(k>0?st->songs[k].sec:0)*48000;
}
static void station_load_locked(const StationList *st){
 pending_=std::string("https://www.youtube.com/watch?v=")+st->id;pending_name_=st->name;cover_.clear();generation++;station_live_locked(st);live_title_.clear();live_artist_.clear();
}
static void wheel_step(int dir){
 Track t;std::string pt,pa;
 {std::lock_guard<std::mutex> lock(mutex_);if(queue_.empty())return;
  const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;
  if(st&&st_pick_<0){   /* inside the station: next song, or the start of this one / the previous one */
   int cur=station_song_at(st,st_now_sec()),k=st_song_>=0?st_song_:cur;
   if(dir>0){int sn=shuf_next_locked(st);if(shuffle_&&st->n>1)k=st_song_<0&&sn>=0?sn:shuf_rand_other(st,k);else k++;}
   else if(st_song_>=0||cur<0||st_now_sec()-st->songs[cur].sec<5)k--;
   if(k<0)k=0;
   if(k<(int)st->n){st_song_=k;switch_at_=steady_ms()+500;pt=st->songs[k].title;pa=st->songs[k].artist;}
   else st_song_=-1;    /* past the last song: the next item of the queue */
  }
  if(pt.empty()){index_=step_locked(index_,dir);t=queue_[index_];switch_at_=steady_ms()+500;pt=t.title;pa=t.artist;}
 }
 radio_track_preview(pt.c_str(),pa.c_str());
}
/* R2 / L2 held on the wheel: the next / previous GTA station while one plays, else the next / previous playlist of the
   account (the page's "My playlists", in its order); one per hold, the choice plays 0.8 s later */
static void station_step(int dir){
 std::string pt,pa;bool refresh=false;
 {std::lock_guard<std::mutex> lock(mutex_);if(index_>=queue_.size())return;const StationList *cur=station_of(queue_[index_].id);
  if(!cur&&st_pick_<0){
   if(pls_.empty()){refresh=true;}
   else{int n=(int)pls_.size(),i=pl_pick_>=0?pl_pick_:pl_from_;pl_from_=-1;pl_dir_=dir;std::string now=source_id(url_,"list");
    if(i<0)for(int k=0;k<n;k++)if(pls_[k].id==now){i=k;break;}
    int m=cycle_step(i,dir);   /* vi-ytm 2.1: only the playlists picked on the page, in the account's order; one that won't open is passed over for the next one picked */
    i=m>=0?m:i<0?(dir>0?0:n-1):(i+(dir>0?1:n-1))%n;pl_pick_=i;st_song_=-1;switch_at_=steady_ms()+800;pt=pls_[i].title;pa=pls_[i].subtitle;}
  }
  else{
  int n=(int)(sizeof STATIONS/sizeof STATIONS[0]),i=st_pick_>=0?st_pick_:(int)(cur-STATIONS);
  i=(i+(dir>0?1:n-1))%n;st_pick_=i;pl_pick_=-1;st_song_=-1;switch_at_=steady_ms()+800;pt=STATIONS[i].name;pa=STATIONS[i].game;}}
 if(refresh){playlists_refresh();yt::log::line("wheel: no playlists of the account yet (signed in?)");return;}
 if(pt.empty())return;
 /* the chosen name on top at once and "Loading…" on the song line until its first song (console 2026-12-10: the name on
    the song line under the old station's name looked odd until the new one played) */
 radio_station_name(pt.c_str());radio_track_preview(L("Cargando…","Loading…"),pa.c_str());yt::log::line("wheel: %s %s",pl_pick_>=0?"playlist":"station",pt.c_str());
}
/* the pending R2 / L2 choice starts playing (from the player thread) */
static void switch_due(){long long at=switch_at_.load();if(!at||steady_ms()<at)return;bool go=false;{std::lock_guard<std::mutex> lock(mutex_);if(switch_at_.load()==at){switch_at_=0;paused_=false;stopped_=false;
  if(st_pick_>=0){station_load_locked(&STATIONS[st_pick_]);st_pick_=-1;pl_pick_=-1;}
  else if(pl_pick_>=0&&(size_t)pl_pick_<pls_.size()){const AccountPlaylist &p=pls_[pl_pick_];pending_="https://music.youtube.com/playlist?list="+p.id;pending_name_=p.title;pl_try_url_=pending_;pl_try_idx_=pl_pick_;
   cover_=p.thumb.rfind("https://",0)==0?p.thumb:std::string();resume_id_.clear();live_title_.clear();live_artist_.clear();pl_pick_=-1;generation++;}
  else{if(st_song_>=0&&index_<queue_.size()){const StationList *st=station_of(queue_[index_].id);if(st&&st_song_<(int)st->n){resume_id_=st->id;resume_frames_=(unsigned long long)st->songs[st_song_].sec*48000;}}st_song_=-1;generation++;}
  go=true;}}if(go)radio_pcm_flush();}
static void action(const std::string&a,int value){
 bool flush=false;int volume=-1;
 {std::lock_guard<std::mutex> lock(mutex_);
 if(a=="next"||a=="prev"||a=="play"||a=="stop"){if(st_pick_>=0||pl_pick_>=0)radio_station_name(name_.c_str());switch_at_=0;st_pick_=-1;pl_pick_=-1;st_song_=-1;}   /* they choose / stop on their own */
 if(a=="volume"||a=="vstep"){volume_=a=="vstep"?(volume_<55?70:volume_<85?100:40):std::max(0,std::min(200,value));volume=volume_;save_locked();radio_volume_shown(volume_);}   /* vstep: Triangle on the wheel, low 40 -> medium 70 -> high 100 */
 else if(a=="seek"){   /* the page's timeline: seconds into the song (into the station's song for a GTA station) */
  if(index_>=queue_.size()||value<0)return;const StationList *st=station_of(queue_[index_].id);unsigned base=0;
  if(st){int k=station_song_at(st,st_now_sec());if(k>=0)base=st->songs[k].sec;}
  resume_id_=queue_[index_].id;resume_frames_=(unsigned long long)(base+(unsigned)value)*48000;switch_at_=0;paused_=false;stopped_=false;generation++;flush=true;
  yt::log::line("seek %s to %u s",resume_id_.c_str(),base+(unsigned)value);}
 else if(a=="pause"){paused_=true;state_=L("En pausa","Paused");flush=true;}
 else if(a=="resume"){paused_=false;stopped_=false;state_=L("Reproduciendo","Playing");}
 else if(a=="stop"){stopped_=true;state_=L("Detenido","Stopped");generation++;flush=true;}
 else if(a=="shuffle"){shuffle_=value<0?!shuffle_:value!=0;if(shuffle_)reshuffle_locked();
  {const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;if(st)shuf_pick_locked(st,station_song_at(st,st_now_sec()));}save_locked();yt::log::line("shuffle %s",shuffle_?"on":"off");
  radio_shuffle_shown(shuffle_);return;}   /* value -1 = toggle (Square on the open wheel); the wheel shows it under the artist */
 else if(a=="endless"){endless_=value<0?!endless_:value!=0;save_locked();return;}
 else if(a=="notify"){notify_=value<0?!notify_:value!=0;save_locked();return;}
 else if(a=="remove"){   /* a song out of the queue (not the one playing) */
  if(value<0||(size_t)value>=queue_.size()||(size_t)value==index_)return;size_t v=(size_t)value;queue_.erase(queue_.begin()+(long)v);if(index_>v)index_--;
  if(shuffle_){std::vector<size_t> o;for(size_t k:order_)if(k!=v)o.push_back(k>v?k-1:k);order_=o;}save_locked();return;}
 else if(a=="up"||a=="down"){   /* a song one place earlier / later in the queue (the playing one stays playing) */
  if(value<0||(size_t)value>=queue_.size())return;size_t v=(size_t)value,w=a=="up"?v-1:v+1;if(a=="up"&&v==0)return;if(w>=queue_.size())return;
  std::swap(queue_[v],queue_[w]);if(index_==v)index_=w;else if(index_==w)index_=v;
  if(shuffle_)for(size_t &k:order_){if(k==v)k=w;else if(k==w)k=v;}save_locked();return;}
 else if(a=="stsong"){   /* a song of the GTA station playing, picked in the page's queue */
  const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;if(!st||value<0||value>=(int)st->n)return;
  resume_id_=st->id;resume_frames_=(unsigned long long)st->songs[value].sec*48000;switch_at_=0;paused_=false;stopped_=false;generation++;flush=true;
  yt::log::line("page: song %d of station %s",value,st->name);}
 else if(!queue_.empty()){
  /* on a GTA station the page's next / previous move between the songs inside it, like a tap of R2 / L2 on the wheel
     (console 2026-12-10: "next" on the page jumped to the next station); past the last song, the next item of the queue */
  const StationList *st=(a=="next"||a=="prev")&&index_<queue_.size()?station_of(queue_[index_].id):nullptr;
  if(st&&st->n){int cur=station_song_at(st,st_now_sec()),k=cur<0?0:cur;
   if(a=="next"){int sn=shuf_next_locked(st);k=sn>=0?sn:cur<0?0:cur+1;}else if(cur<0||st_now_sec()-st->songs[cur].sec<5)k=cur-1;
   if(k<0)k=0;
   if(k<(int)st->n){resume_id_=st->id;resume_frames_=(unsigned long long)st->songs[k].sec*48000;paused_=false;stopped_=false;generation++;
    yt::log::line("page %s inside station %s: song %d",a.c_str(),st->name,k);flush=true;}}
  if(!flush){
  if(a=="next")index_=step_locked(index_,1);else if(a=="prev")index_=step_locked(index_,-1);else if(a=="play"&&value>=0&&(size_t)value<queue_.size())index_=(size_t)value;else return;
  paused_=false;stopped_=false;generation++;flush=true;}
 }}
 if(flush)radio_pcm_flush();if(volume>=0)radio_volume(volume);
}
/* a song picked from the search: plays now, then the radio goes on with the queue it had (the song is put right after
   the current one; with an empty queue it is the queue) */
static void play_now(const Track &track){
 {std::lock_guard<std::mutex> lock(mutex_);
  if(queue_.empty()){queue_={track};index_=0;order_={0};}else{if(shuffle_)sync_order_locked();size_t cur=index_;index_=std::min(index_+1,queue_.size());queue_.insert(queue_.begin()+(long)index_,track);
   if(shuffle_){size_t at=0;for(size_t k=0;k<order_.size();k++){if(order_[k]>=index_)order_[k]++;if(order_[k]==cur)at=k+1;}order_.insert(order_.begin()+(long)at,index_);}}
  paused_=false;stopped_=false;error_.clear();generation++;save_locked();}
 radio_pcm_flush();
}
/* a song from the search put right after the current one, without stopping it (the web page's "Play next") */
static void play_next(const Track &track){
 std::lock_guard<std::mutex> lock(mutex_);
 if(queue_.empty()){queue_={track};index_=0;order_={0};stopped_=false;paused_=false;generation++;save_locked();return;}
 if(shuffle_)sync_order_locked();size_t cur=index_,at=index_+1;queue_.insert(queue_.begin()+(long)at,track);
 if(shuffle_){size_t pos=0;for(size_t k=0;k<order_.size();k++){if(order_[k]>=at)order_[k]++;if(order_[k]==cur)pos=k+1;}order_.insert(order_.begin()+(long)pos,at);}
 save_locked();
}
/* Like for the song playing (wheel: hold Square; web page): adds it to the account's Liked Music */
static void like_current(){
 std::string id,title;{std::lock_guard<std::mutex> lock(mutex_);if(index_>=queue_.size())return;id=queue_[index_].id;title=queue_[index_].title;}
 std::thread([id,title]{std::string e;bool ok=source_like(id,e);
  std::string msg=ok?std::string(L("Miami YTRadio: Me gusta ♥ ","Miami YTRadio: Liked ♥ "))+title:std::string(L("Miami YTRadio: no se pudo marcar Me gusta: ","Miami YTRadio: could not like the song: "))+e;
  radio_notify(msg.c_str());yt::log::line("like %s: %s",id.c_str(),ok?"ok":e.c_str());}).detach();
}
static std::string url_decode(const std::string&s){std::string o;for(size_t i=0;i<s.size();i++){if(s[i]=='+')o+=' ';else if(s[i]=='%'&&i+2<s.size()&&isxdigit((unsigned char)s[i+1])&&isxdigit((unsigned char)s[i+2])){o+=(char)strtol(s.substr(i+1,2).c_str(),nullptr,16);i+=2;}else o+=s[i];}return o;}
static std::string status(){if(account_failed())net_probe();   /* vi-ytm 2.1: no sign-in code: is Google blocked? */
 uint32_t ring[8];int ready=radio_game_status(ring);char diag[512];radio_game_diag(diag,sizeof diag);std::lock_guard<std::mutex> lock(mutex_);if(net_.kind!=NetCheck::ok)net_probe();   /* vi-ytm 2.1: checked again (every 60 s) until the block is gone */std::string s="{\"pid\":"+std::to_string(getpid())+",\"state\":"+quote(state_)+",\"title\":"+quote(title_)+",\"error\":"+quote(error_)+",\"url\":"+quote(url_)+",\"index\":"+std::to_string(index_)+",\"next\":"+(queue_.size()>1?std::to_string(step_locked(index_<queue_.size()?index_:0,1)):std::string("-1"))+",\"volume\":"+std::to_string(volume_)+",\"game_ready\":"+(ready?"true":"false")+",\"audio_blocks\":"+std::to_string(ring[6])+",\"name\":"+quote(name_)+",\"lang\":\""+(ui_es()?"es":"en")+"\",\"paused\":"+(paused_?"true":"false")+",\"stopped\":"+(stopped_?"true":"false")+",\"podcast\":"+(podcast_?"true":"false")+",\"shuffle\":"+(shuffle_?"true":"false")+",\"endless\":"+(endless_?"true":"false")+",\"notify\":"+(notify_?"true":"false")+",\"pos\":"+std::to_string(play_frames_.load()/48000)+[&]{   /* the timeline: the song, or the station's song */
  unsigned pos=(unsigned)(play_frames_.load()/48000),len=(unsigned)length_s_;const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;
  if(st){int k=station_song_at(st,pos);if(k>=0){unsigned from=st->songs[k].sec,to=k+1<(int)st->n?st->songs[k+1].sec:len;pos-=from;len=to>from?to-from:0;}}
  return ",\"tpos\":"+std::to_string(pos)+",\"tlen\":"+std::to_string(len);}()+",\"live_title\":"+quote(live_title_)+",\"live_artist\":"+quote(live_artist_)+[&]{   /* on a GTA station, its next song (the page's "Up next") */
  const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;if(!st)return std::string();
  int k=station_song_at(st,(unsigned)(play_frames_.load()/48000)),nx=shuf_next_locked(st);if(nx<0)nx=k>=0?k+1:-1;if(nx<0||nx>=(int)st->n)return std::string();
  return ",\"st_next\":"+std::to_string(nx)+",\"live_next\":{\"title\":"+quote(st->songs[nx].title)+",\"artist\":"+quote(st->songs[nx].artist)+"}";}()+[&]{
  /* on a GTA station, its songs and the one playing: the page's queue lists them */
  const StationList *st=index_<queue_.size()?station_of(queue_[index_].id):nullptr;if(!st||!st->n)return std::string();
  std::string o=",\"st_cur\":"+std::to_string(station_song_at(st,(unsigned)(play_frames_.load()/48000)))+",\"st_songs\":[";
  for(unsigned i=0;i<st->n;i++){if(i)o+=',';o+="{\"title\":"+quote(st->songs[i].title)+",\"artist\":"+quote(st->songs[i].artist)+"}";}
  return o+"]";}()+",\"history\":["+[&]{std::string h;for(size_t i=0;i<history_.size();i++){if(i)h+=',';h+="{\"id\":"+quote(history_[i].id)+",\"title\":"+quote(history_[i].title)+",\"artist\":"+quote(history_[i].artist)+"}";}return h;}()+"]"+",\"account\":"+account_json()+",\"net\":{\"kind\":\""+(net_.kind==NetCheck::dns_blocked?"dns":net_.kind==NetCheck::offline?"offline":"")+"\",\"blocked\":["+[&]{std::string o;for(size_t i=0;i<net_.blocked.size();i++){if(i)o+=',';o+=quote(net_.blocked[i]);}return o;}()+"]}"+",\"cycle\":["+[&]{std::string c;for(const auto&id:cycle_){if(!c.empty())c+=',';c+=quote(id);}return c;}()+"]"+",\"game\":"+diag+",\"queue\":[";for(size_t i=0;i<queue_.size();i++){if(i)s+=',';const StationList *qs=station_of(queue_[i].id);   /* a station shows its name and game (loaded from the page, its title was the video id) */
  s+="{\"id\":"+quote(queue_[i].id)+",\"title\":"+quote(qs?std::string(qs->name):queue_[i].title)+",\"artist\":"+quote(qs?std::string(qs->game):queue_[i].artist)+"}";}return s+"]}";}
/* one playlist load (its own thread): plays as soon as the first page is in, the rest is added while it plays; a newer
   load (load_gen) stops it. The saved song is looked for in every page until found. */
static void loader(std::string load,std::string hint,unsigned mine){
 std::string name,error;bool first=true,restoring,restoring_moved=false;
 {std::lock_guard<std::mutex> lock(mutex_);restoring=!saved_track_.empty()&&(load==url_||url_.empty());podcast_=false;}
 /* vi-ytm 2.0: a podcast gets its own cover on the wheel and starts at its newest episode (shuffle or not) */
 bool pod=false;{std::string lid=source_id(load,"list"),pn,pc;if(!lid.empty()&&podcast_info(lid,pn,pc)&&!pc.empty()){pod=true;
  std::lock_guard<std::mutex> lock(mutex_);if(load_gen.load()!=mine)return;podcast_=true;cover_=pc;if(hint.empty())hint=pn;yt::log::line("podcast %s: \"%s\"",lid.c_str(),pn.c_str());}}
 bool ok=source_playlist(load,name,error,[&](const std::vector<Track>&tracks){
  std::lock_guard<std::mutex> lock(mutex_);if(load_gen.load()!=mine)return false;
  queue_=tracks;if(first){index_=shuffle_&&!restoring&&!pod?std::uniform_int_distribution<size_t>(0,tracks.size()-1)(rng_):0;order_.clear();}
  if(restoring)for(size_t i=0;i<queue_.size();i++)if(queue_[i].id==saved_track_){restoring=false;saved_track_.clear();if(index_!=i){index_=i;restoring_moved=true;if(!first)generation++;}break;}
  if(shuffle_){if(first||restoring_moved)reshuffle_locked();else sync_order_locked();}restoring_moved=false;
  if(first){first=false;loading_=false;{bool keep=false;for(auto&t:tracks)if(t.id==resume_id_)keep=true;if(!keep){resume_id_.clear();resume_frames_=0;}}   /* the old song's spot, kept for a failed load */
const StationList *st=station_of(source_id(load,"v"));   /* a GTA station keeps its own name; after a restart the saved name */
   name_=!name.empty()?name:!hint.empty()?hint:st?std::string(st->name):(load==url_?name_:std::string());url_=load;radio_station_name(name_.c_str());stopped_=false;paused_=false;error_.clear();generation++;}
  save_locked();return true;});
 int retry=0;
 {std::lock_guard<std::mutex> lock(mutex_);if(load_gen.load()!=mine)return;
 if(restoring)saved_track_.clear();
 loading_=false;
 if(!ok){error_=error;state_=L("No se pudo cargar la playlist","Could not load the playlist");if(net_error(error))net_probe();}
 yt::log::line("playlist %s: %zu songs, name \"%s\"%s",load.c_str(),queue_.size(),name_.c_str(),ok?"":" (failed)");
 if(load==pl_try_url_){pl_try_url_.clear();
  if(ok)pl_skips_=0;
  else if(++pl_skips_<(int)pls_.size()&&pl_skips_<10){pl_from_=pl_try_idx_;retry=pl_dir_;yt::log::line("wheel: that playlist can't be opened: the next one");}
  else{pl_skips_=0;radio_station_name(name_.c_str());radio_track_title(title_.c_str(),index_<queue_.size()?queue_[index_].artist.c_str():"");}}}   /* none opened: the wheel shows the song playing again */
 if(retry)station_step(retry);
}
/* a song that can't be played (age check, removed video, 403 on every format, broken file) is skipped instead of
   stopping the radio: the saved position pointed at it, so after a restart the station stayed silent until
   settings.json was deleted (issue #13). After 8 in a row it stops with the error, so a dead connection doesn't spin. */
static int fails_;
static void skip_or_stop(size_t idx,unsigned epoch,const std::string&why,const char*state){
 if(net_error(why))net_probe();
 std::lock_guard<std::mutex> lock(mutex_);if(generation.load()!=epoch||stopped_)return;
 error_=why;
 if(queue_.size()>1&&++fails_<8){index_=step_locked(idx,1);generation++;yt::log::line("song %zu can't be played (%s): skipped",idx,why.c_str());save_locked();}
 else{fails_=0;state_=state;stopped_=true;}
}
static void player(){
 std::future<Song> ahead;std::string ahead_id;Song last_song;std::shared_ptr<std::atomic<unsigned>> ahead_cancel;
 for(;;){unsigned epoch;Track track;size_t idx;std::string load,hint;
  {std::lock_guard<std::mutex> lock(mutex_);epoch=generation.load();load=pending_;pending_.clear();hint=pending_name_;pending_name_.clear();if(!load.empty())state_=L("Cargando playlist","Loading playlist");}
  if(!load.empty()){{std::lock_guard<std::mutex> lock(mutex_);loading_=true;
    if(resume_id_.empty()&&index_<queue_.size()){resume_id_=queue_[index_].id;resume_frames_=play_frames_.load();}}   /* a failed load goes on where it was */
   std::thread(loader,load,hint,++load_gen).detach();continue;}
  {std::lock_guard<std::mutex> lock(mutex_);if(stopped_||paused_||queue_.empty()||loading_){track={};}else{idx=index_;track=queue_[idx];state_=L("Preparando audio","Preparing audio");error_.clear();}}
  if(track.id.empty()){switch_due();wait_ms(100);continue;}
  if(track.title!=track.id){radio_track_title(track.title.c_str(),track.artist.c_str());std::lock_guard<std::mutex> lock(mutex_);title_=track.title;}
  Song song;
  if(last_song.ready()&&last_song.track.id==track.id)song=std::move(last_song);   /* same recording again (a jump inside a station): no new download */
  last_song=Song{};
  if(!song.ready()&&ahead.valid()){if(ahead_id!=track.id)ahead_cancel->store(1);auto cached=ahead.get();if(ahead_id==track.id&&cached.ready())song=std::move(cached);}
  if(!song.ready()&&generation.load()==epoch)song=source_song(track,generation,epoch);
  if(generation.load()!=epoch)continue;
  if(!song.ready()){skip_or_stop(idx,epoch,song.error,L("No se pudo reproducir la cancion","Could not play the song"));continue;}
  /* endless radio: the last song of the queue started, so what YouTube plays after it is added now (while it plays) */
  {bool at_end=false;{std::lock_guard<std::mutex> lock(mutex_);size_t n=queue_.size();if(endless_&&n&&idx<n){if(!shuffle_)at_end=idx+1==n;else{sync_order_locked();at_end=!order_.empty()&&order_.back()==idx;}}}
   static std::string endless_done;if(at_end&&endless_done==track.id)at_end=false;if(at_end)endless_done=track.id;
   if(at_end&&station_of(track.id)){const StationList *st=station_of(track.id);int n=(int)(sizeof STATIONS/sizeof STATIONS[0]);const StationList &nx=STATIONS[((st-STATIONS)+1)%n];
    std::lock_guard<std::mutex> lock(mutex_);if(generation.load()==epoch){bool have=false;for(auto&t:queue_)if(t.id==nx.id)have=true;if(!have){queue_.push_back({nx.id,nx.name,nx.game});if(shuffle_)sync_order_locked();yt::log::line("endless radio: next station %s",nx.name);}}at_end=false;}
   if(at_end){auto more=source_related(track.id,song.length_s>=20*60);std::lock_guard<std::mutex> lock(mutex_);if(generation.load()==epoch&&!more.empty()){std::set<std::string> have;for(auto&t:queue_)have.insert(t.id);size_t added=0;
    for(auto&t:more)if(queue_.size()<2000&&have.insert(t.id).second){queue_.push_back(t);added++;}if(shuffle_)sync_order_locked();yt::log::line("endless radio: %zu songs added after %s",added,track.id.c_str());}}}
  unsigned long long skip=0;
  Track next;{std::lock_guard<std::mutex> lock(mutex_);if(generation.load()!=epoch)continue;title_=song.track.title;state_=L("Reproduciendo","Playing");next=queue_[step_locked(idx,1)];
   if(!resume_id_.empty()&&resume_id_==track.id){skip=resume_frames_;resume_id_.clear();resume_frames_=0;}   /* only for that song: a load in progress may start the old queue for a moment */
   play_frames_=skip;fails_=0;length_s_=song.length_s;net_={};
   if(history_.empty()||history_.front().id!=song.track.id){history_.insert(history_.begin(),song.track);if(history_.size()>50)history_.pop_back();}
   save_locked();}
  if(notify_&&!station_of(song.track.id)){std::string m="♪ "+song.track.title+(song.track.artist.empty()?"":" · "+song.track.artist);radio_notify(m.c_str());}
  if(skip)yt::log::line("resuming %s at %llu s",track.id.c_str(),skip/48000);
  if(!(ahead.valid()&&ahead_id==next.id)&&next.id!=song.track.id){   /* already on its way (a jump inside a station restarts this one) */
   if(ahead.valid()){ahead_cancel->store(1);ahead.get();}
   ahead_id=next.id;ahead_cancel=std::make_shared<std::atomic<unsigned>>(0);{auto tok=ahead_cancel;ahead=std::async(std::launch::async,[next,tok]{return source_song(next,*tok,0);});}}
  const StationList *sl=station_of(song.track.id);int live_k=-2;std::string disp_title=song.track.title,disp_artist=song.track.artist;
  /* a station shows the song at its start position at once (console 2026-12-10: the video's title flashed on the wheel
     before the song's name) */
  if(sl){disp_title=sl->name;disp_artist=sl->game;}   /* a station without its song list (talk stations): its name, not the video's title */
  if(sl){int k=station_song_at(sl,(unsigned)(skip/48000));if(k>=0){live_k=k;disp_title=sl->songs[k].title;disp_artist=sl->songs[k].artist;}}
  {std::lock_guard<std::mutex> lock(mutex_);live_title_=live_k>=0?disp_title:std::string();live_artist_=live_k>=0?disp_artist:std::string();if(sl)shuf_pick_locked(sl,live_k);}
  if(live_k>=0)yt::log::line("station %s: %s - %s",song.track.id.c_str(),disp_artist.c_str(),disp_title.c_str());
  /* a station's notification for the song it starts on (tuning in, R2 / L2, Next / Previous, shuffle inside the station:
     all restart the video at a song); later songs of the same video are notified as they come (below) */
  if(notify_&&sl){std::string m="♪ "+disp_title+(disp_artist.empty()?"":" · "+disp_artist);radio_notify(m.c_str());}
  radio_track_title(disp_title.c_str(),disp_artist.c_str());
  double seeked=0;double start_s=skip?(double)skip/48000:0;
  std::string error;bool done=decode_song(song,[&](const int16_t*pcm,size_t frames){
   size_t pos=0;if(skip&&seeked>0)skip=0;if(skip){size_t drop=skip<frames?(size_t)skip:frames;skip-=drop;pos=drop;}
   while(pos<frames){switch_due();if(generation.load()!=epoch)return false;bool pause,stop;int volume;{std::lock_guard<std::mutex> lock(mutex_);pause=paused_;stop=stopped_;volume=volume_;}if(stop)return false;if(pause){wait_ms(20);continue;}
    int n=radio_pcm_push(pcm+pos*2,frames-pos);if(n>0){pos+=(size_t)n;unsigned long long pf=play_frames_.fetch_add((unsigned long long)n)+(unsigned long long)n;
     if(sl){int k=station_song_at(sl,(unsigned)(pf/48000));
      if(k!=live_k&&live_k>=0&&k==live_k+1){   /* a song of the station ended: with shuffle on, its random pick plays next */
       std::lock_guard<std::mutex> lock(mutex_);int sn=shuf_next_locked(sl);
       if(sn>=0&&sn!=k){resume_id_=sl->id;resume_frames_=(unsigned long long)sl->songs[sn].sec*48000;generation++;yt::log::line("shuffle in station %s: song %d",sl->name,sn);return false;}}
      if(k!=live_k){live_k=k;
       if(k>=0){disp_title=sl->songs[k].title;disp_artist=sl->songs[k].artist;}else{disp_title=sl->name;disp_artist=sl->game;}
       {std::lock_guard<std::mutex> lock(mutex_);live_title_=k>=0?disp_title:std::string();live_artist_=k>=0?disp_artist:std::string();if(k>=0)shuf_pick_locked(sl,k);}
       if(k>=0){yt::log::line("station %s: %s - %s",song.track.id.c_str(),disp_artist.c_str(),disp_title.c_str());
        if(notify_){std::string m="♪ "+disp_title+(disp_artist.empty()?"":" · "+disp_artist);radio_notify(m.c_str());}}}}if(pf/480000!=(pf-(unsigned long long)n)/480000){std::lock_guard<std::mutex> lock(mutex_);if(generation.load()==epoch)save_locked();}radio_volume(volume);if(!switch_at_.load())radio_track_title(disp_title.c_str(),disp_artist.c_str());std::lock_guard<std::mutex> lock(mutex_);fails_=0;state_=L("Reproduciendo","Playing");}else{if(n<0){std::lock_guard<std::mutex> lock(mutex_);state_=L("Esperando radio del juego","Waiting for the game's radio");}wait_ms(5);}
   }return true;
  },error,start_s,&seeked);
  last_song=std::move(song);   /* kept for a jump inside it (R2 / L2 in a station, the page's timeline); dropped when the next song starts */
  bool failed=false;
  {std::lock_guard<std::mutex> lock(mutex_);if(generation.load()==epoch){if(done){play_frames_=0;if(switch_at_.load())switch_at_=0;else index_=step_locked(idx,1);}else failed=!stopped_;}}
  if(failed)skip_or_stop(idx,epoch,error,L("Error de audio","Audio error"));
 }
}
/* vi-ytm 1.0.6: the wheel icon follows what plays: a GTA station's picture, else the playlist's cover (the page sends
   it; YouTube's own default for a playlist is its first song's picture, used when there is none), else Miami YT.
   Pictures are decoded here and made into textures once per game (radio_icon_set). */
/* vi-ytm 1.0.6 later (console 2026-12-10: the picture changed after the name, once the new playlist had loaded and the
   wheel was closed): it follows the R2 / L2 choice at once, like the name, and every picture is fetched ahead (stations and
   the account's playlists, once) so the game only has to make the texture (~0.25 s). Decoded pictures are kept here. */
static std::mutex icm_;static std::map<std::string,std::vector<unsigned char>> icc_;
static bool icon_get(const std::string&key,const std::string&url,const std::string&alt,std::vector<unsigned char>&out,std::string&from){
 {std::lock_guard<std::mutex> l(icm_);auto it=icc_.find(key);if(it!=icc_.end()){out=it->second;from="kept";return true;}}
 from=url;if((url.empty()||!cover_from_url(url,out))&&(alt.empty()||!cover_from_url(from=alt,out)))return false;
 std::lock_guard<std::mutex> l(icm_);icc_[key]=out;
 if(key.rfind("song:",0)==0){static std::deque<std::string> songs;songs.push_back(key);while(songs.size()>64){icc_.erase(songs.front());songs.pop_front();}}   /* vi-ytm 2.1: a cover per song, the last 64 kept */
 return true;}
static std::string pl_key(const std::string&id){return "pl:https://music.youtube.com/playlist?list="+id;}
static std::string https_or_empty(const std::string&u){return u.rfind("https://",0)==0?u:std::string();}
static void icon_prefetch(){
 std::vector<AccountPlaylist> l;{std::lock_guard<std::mutex> lock(mutex_);l=pls_;}
 int n=0;std::vector<unsigned char> rgba;std::string from;
 for(const auto&s:STATIONS)if(icon_get(std::string("st:")+s.id,std::string("https://i.ytimg.com/vi/")+s.id+"/hqdefault.jpg","",rgba,from))n++;
 for(const auto&p:l)if(!https_or_empty(p.thumb).empty()&&icon_get(pl_key(p.id),p.thumb,"",rgba,from))n++;
 yt::log::line("icon: %d pictures fetched ahead",n);}
static void icon_worker(){
 std::string last;bool pre=false;
 for(int tick=0;;tick++){wait_ms(100);
  std::string key,url,alt,next_cover,pl_key_alt,pl_url_alt;bool have_pls;
  {std::lock_guard<std::mutex> lock(mutex_);have_pls=!pls_.empty();
   if(st_pick_>=0){const StationList&s=STATIONS[st_pick_];key=std::string("st:")+s.id;url=std::string("https://i.ytimg.com/vi/")+s.id+"/hqdefault.jpg";}
   else if(pl_pick_>=0&&(size_t)pl_pick_<pls_.size()){key=pl_key(pls_[pl_pick_].id);url=https_or_empty(pls_[pl_pick_].thumb);}
   else if(!pending_.empty()||(loading_&&!pl_try_url_.empty())){key="pl:"+(pending_.empty()?pl_try_url_:pending_)+(podcast_?"#podcast":"");url=cover_;}   /* chosen, still loading: not the old one back for a moment */
   else if(index_<queue_.size()&&station_of(queue_[index_].id)){key="st:"+queue_[index_].id;url="https://i.ytimg.com/vi/"+queue_[index_].id+"/hqdefault.jpg";}
   /* fork: a playlist shows its own cover (the persona's art; upstream 2.1 shows the playing song's instead), the playing
      song's picture only when the playlist has none (a pasted link); a podcast keeps its own cover. Every picture stays
      in the game until it closes (vipatch.c, IC_MAX): when only a few are left, songs not shown yet take the playlist's
      cover, so stations and playlists still get theirs */
   else if(!podcast_&&index_<queue_.size()&&!queue_[index_].id.empty()){
    if(!cover_.empty()&&!url_.empty()){key="pl:"+url_;url=cover_;alt="https://i.ytimg.com/vi/"+queue_[index_].id+"/hqdefault.jpg";}
    else{key="song:"+queue_[index_].id;url="https://i.ytimg.com/vi/"+queue_[index_].id+"/hqdefault.jpg";
     if(!url_.empty()){alt=cover_;pl_key_alt="pl:"+url_;pl_url_alt=cover_;}
     size_t nx=step_locked(index_,1);if(nx<queue_.size()&&nx!=index_&&!station_of(queue_[nx].id))next_cover=queue_[nx].id;}}
   else if(!url_.empty()&&!queue_.empty()){key="pl:"+url_+(podcast_?"#podcast":"");url=cover_;alt="https://i.ytimg.com/vi/"+queue_[0].id+"/hqdefault.jpg";}
   else key="default";}
  if(!pre&&(have_pls||tick>600)){pre=true;std::thread(icon_prefetch).detach();}
  if(key==last)continue;last=key;
  if(!next_cover.empty())std::thread([next_cover]{std::vector<unsigned char> px;std::string f;icon_get("song:"+next_cover,"https://i.ytimg.com/vi/"+next_cover+"/hqdefault.jpg","",px,f);}).detach();   /* the next song's cover ready ahead */
  if(key=="default"){radio_icon_set("default",nullptr);continue;}
  std::vector<unsigned char> rgba;std::string from;
  if(icon_get(key,url,alt,rgba,from)){
   std::string tex=key;
   if(key.rfind("song:",0)==0){   /* vi-ytm 2.1: one texture per picture (an album's songs share one), by what it looks like */
    tex=cover_key(rgba);
    if(tex.empty())tex=key;
    else if(!radio_icon_known(tex.c_str())&&radio_icon_room()<=24){   /* few pictures left in this game: the playlist's cover */
     std::vector<unsigned char> pl;std::string pf;
     if(!pl_key_alt.empty()&&icon_get(pl_key_alt,pl_url_alt,"",pl,pf)){radio_icon_set(pl_key_alt.c_str(),pl.data());yt::log::line("icon: %s: %d pictures left in this game, the playlist's cover",key.c_str(),radio_icon_room());}
     else radio_icon_set("default",nullptr);
     continue;}}
   radio_icon_set(tex.c_str(),rgba.data());yt::log::line("icon: %s%s%s from %s",key.c_str(),tex==key?"":" as ",tex==key?"":tex.c_str(),from.c_str());}
  else{yt::log::line("icon: %s: no picture from %s: Miami YT",key.c_str(),url.c_str());radio_icon_set("default",nullptr);}
 }
}
static std::string lan_ip();
static int bind_socket(int type,int port,bool loopback){int fd=socket(AF_INET,type,0);if(fd<0)return -1;int one=1;if(type==SOCK_STREAM)setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(loopback?INADDR_LOOPBACK:INADDR_ANY);if(bind(fd,(sockaddr*)&a,sizeof a)){close(fd);return -1;}return fd;}
static bool send_all(int fd,const std::string&s){size_t p=0;while(p<s.size()){ssize_t n=send(fd,s.data()+p,s.size()-p,MSG_NOSIGNAL);if(n<=0)return false;p+=(size_t)n;}return true;}
static void reply(int fd,int code,const char*type,const std::string&body,const char*cache="no-store"){std::string h="HTTP/1.1 "+std::to_string(code)+(code==200?" OK\r\n":" Error\r\n")+"Content-Type: "+type+"\r\nContent-Length: "+std::to_string(body.size())+"\r\nConnection: close\r\nCache-Control: "+cache+"\r\nX-Content-Type-Options: nosniff\r\n\r\n";send_all(fd,h);send_all(fd,body);}
static void request(int fd){
 timeval timeout{2,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);std::string raw;char chunk[2048];size_t end=std::string::npos;
 while((end=raw.find("\r\n\r\n"))==std::string::npos){ssize_t n=recv(fd,chunk,sizeof chunk,0);if(n<=0||raw.size()+(size_t)n>12288)return;raw.append(chunk,(size_t)n);}
 auto first=raw.find("\r\n");std::string line=raw.substr(0,first);bool get=line.rfind("GET ",0)==0,post=line.rfind("POST ",0)==0;auto space=line.find(' ');auto space2=line.find(' ',space+1);if(space==std::string::npos||space2==std::string::npos)return;std::string path=line.substr(space+1,space2-space-1);
 if(get){if(path=="/")reply(fd,200,"text/html; charset=utf-8",WEB_UI);else if(path=="/bg.jpg")reply(fd,200,"image/jpeg",std::string((const char*)BG_JPG,sizeof BG_JPG),"public, max-age=86400");else if(path=="/logo.png")reply(fd,200,"image/png",app_icon_png(),"public, max-age=86400");else if(path=="/app")reply(fd,200,"text/html; charset=utf-8",app_page(lan_ip(),9201));else if(path.rfind("/api/podcasts?q=",0)==0){std::string q=url_decode(path.substr(16));if(q.size()>200)q.resize(200);std::string e;auto l=q.empty()?std::vector<Found>{}:podcast_search(q,e);if(!e.empty())net_probe();std::string j="{\"error\":"+quote(e)+",\"podcasts\":[";for(size_t i=0;i<l.size();i++){if(i)j+=',';j+="{\"id\":"+quote(l[i].id)+",\"title\":"+quote(l[i].title)+",\"artist\":"+quote(l[i].artist)+",\"thumb\":"+quote(l[i].thumb)+"}";}reply(fd,200,"application/json; charset=utf-8",j+"]}");}
 else if(path.rfind("/api/search?q=",0)==0){std::string q=url_decode(path.substr(14));if(q.size()>200)q.resize(200);std::string e;auto l=q.empty()?std::vector<Found>{}:source_search(q,e);if(!e.empty())net_probe();std::string j="{\"error\":"+quote(e)+",\"songs\":[";for(size_t i=0;i<l.size();i++){if(i)j+=',';j+="{\"id\":"+quote(l[i].id)+",\"title\":"+quote(l[i].title)+",\"artist\":"+quote(l[i].artist)+",\"thumb\":"+quote(l[i].thumb)+"}";}reply(fd,200,"application/json; charset=utf-8",j+"]}");}else if(path=="/api/status")reply(fd,200,"application/json; charset=utf-8",status());else if(path=="/api/account/playlists"){std::string e;auto l=account_playlists(e);if(!e.empty())net_probe();if(!l.empty()){std::lock_guard<std::mutex> lock(mutex_);pls_=l;}std::string j="{\"error\":"+quote(e)+",\"playlists\":[";for(size_t i=0;i<l.size();i++){if(i)j+=',';j+="{\"id\":"+quote(l[i].id)+",\"title\":"+quote(l[i].title)+",\"subtitle\":"+quote(l[i].subtitle)+",\"thumb\":"+quote(l[i].thumb)+"}";}reply(fd,200,"application/json; charset=utf-8",j+"]}");}else reply(fd,404,"text/plain",L("Ruta no encontrada","Not found"));return;}
 if(!post){reply(fd,405,"text/plain",L("Metodo no permitido","Method not allowed"));return;}
 size_t length=0;bool marker=false;for(size_t p=first+2;p<end;){auto e=raw.find("\r\n",p);auto h=raw.substr(p,e-p);if(!strncasecmp(h.c_str(),"Content-Length:",15)){char*tail=nullptr;long n=strtol(h.c_str()+15,&tail,10);if(n<0||n>4096||!tail||*tail){reply(fd,413,"text/plain",L("Solicitud demasiado grande","Request too large"));return;}length=(size_t)n;}if(!strncasecmp(h.c_str(),"X-VI-YTM:",9)){auto value=h.substr(9);value.erase(0,value.find_first_not_of(" \t"));if(value=="1")marker=true;}p=e+2;}
 if(!marker){reply(fd,403,"text/plain",L("Cabecera requerida","Header required"));return;}size_t body_at=end+4;while(raw.size()-body_at<length){ssize_t n=recv(fd,chunk,std::min(sizeof chunk,length-(raw.size()-body_at)),0);if(n<=0)return;raw.append(chunk,(size_t)n);}yyjson_doc*d=yyjson_read(raw.data()+body_at,length,0);if(!d){reply(fd,400,"text/plain",L("JSON no valido","Invalid JSON"));return;}auto*r=yyjson_doc_get_root(d);bool valid=false;
 if(path=="/api/load"){auto u=string_get(r,"url");if(!source_id(u,"list").empty()||source_id(u,"v").size()==11){std::lock_guard<std::mutex> lock(mutex_);pending_=u;pending_name_=string_get(r,"name").substr(0,120);{auto cv=string_get(r,"cover");cover_=cv.rfind("https://",0)==0&&cv.size()<600?cv:std::string();}generation++;station_live_locked(station_of(source_id(u,"v")));live_title_.clear();live_artist_.clear();valid=true;}}
 else if(path=="/api/playnow"){auto id=string_get(r,"id");if(source_id(id,"v").size()==11){play_now({id,string_get(r,"title").substr(0,200),string_get(r,"artist").substr(0,120)});valid=true;}}
 else if(path=="/api/playnext"){auto id=string_get(r,"id");if(source_id(id,"v").size()==11){play_next({id,string_get(r,"title").substr(0,200),string_get(r,"artist").substr(0,120)});valid=true;}}
 else if(path=="/api/account/login"){account_login();valid=true;}
 else if(path=="/api/account/logout"){account_logout();valid=true;}
 else if(path=="/api/action"){auto a=string_get(r,"action");int v=(int)yyjson_get_int(yyjson_obj_get(r,"value"));if(a=="next"||a=="prev"||a=="pause"||a=="resume"||a=="stop"||a=="play"||a=="seek"||a=="volume"||a=="shuffle"||a=="endless"||a=="notify"||a=="remove"||a=="up"||a=="down"||a=="stsong"){action(a,v);valid=true;}else if(a=="like"){like_current();valid=true;}}
 else if(path=="/api/cycle"){auto id=string_get(r,"id");   /* vi-ytm 2.1: a playlist in / out of the wheel's held L2 / R2 cycle */
  if(cycle_id_ok(id)){std::lock_guard<std::mutex> lock(mutex_);bool on=yyjson_get_bool(yyjson_obj_get(r,"on"));if(on){if(cycle_.size()<500)cycle_.insert(id);}else cycle_.erase(id);save_locked();valid=true;}}
 yyjson_doc_free(d);if(valid){if(path=="/api/load")radio_pcm_flush();reply(fd,200,"application/json","{\"ok\":true}");}else reply(fd,400,"text/plain",L("Solicitud no valida","Invalid request"));
}
static void controls(int fd){for(;;){char b[128];sockaddr_in peer{};socklen_t len=sizeof peer;ssize_t n=recvfrom(fd,b,sizeof b-1,0,(sockaddr*)&peer,&len);if(n<=0)continue;b[n]=0;std::string c=b;auto e=c.find_first_of("\r\n");if(e!=std::string::npos)c.resize(e);if(c=="wnext"||c=="wprev")wheel_step(c=="wnext"?1:-1);else if(c=="snext"||c=="sprev")station_step(c=="snext"?1:-1);else if(c=="next"||c=="prev"||c=="pause"||c=="resume"||c=="stop")action(c,0);else if(c.rfind("vol ",0)==0)action("volume",atoi(c.c_str()+4));else if(c=="shuf")action("shuffle",-1);else if(c=="vstep")action("vstep",0);else if(c=="like")like_current();else if(c=="quit"){yt::log::line("quit requested by a newer instance");radio_game_quiesce();_exit(0);}else if(c=="status"){std::string s=status();sendto(fd,s.data(),s.size(),0,(sockaddr*)&peer,len);}}}
/* the console's LAN address: a UDP socket "connected" to an outside address (nothing is sent) gets the address of the
   interface that would be used; 0.0.0.0 / failure = no network yet */
static std::string lan_ip(){int s=socket(AF_INET,SOCK_DGRAM,0);if(s<0)return "";sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(53);a.sin_addr.s_addr=htonl(0x08080808);std::string ip;
 if(!connect(s,(sockaddr*)&a,sizeof a)){sockaddr_in me{};socklen_t l=sizeof me;if(!getsockname(s,(sockaddr*)&me,&l)&&me.sin_addr.s_addr){char b[INET_ADDRSTRLEN];if(inet_ntop(AF_INET,&me.sin_addr,b,sizeof b))ip=b;}}close(s);return ip;}
/* at launch: a notification with the address of the web page (waits up to a minute for the network when autoloaded early) */
static void announce(){std::string ip;for(int i=0;i<60&&ip.empty();i++){ip=lan_ip();if(ip.empty())wait_ms(1000);}
 std::string msg=ip.empty()?std::string(L("Miami YTRadio: configura la radio en el puerto 9201 (http://IP-de-la-PS5:9201)","Miami YTRadio: set up the radio on port 9201 (http://PS5-IP:9201)")):std::string(L("Miami YTRadio: configura la radio en http://","Miami YTRadio: set up the radio at http://"))+ip+":9201";
 radio_notify(msg.c_str());yt::log::line("%s",msg.c_str());}
int main(){
 radio_notify(L("Miami YTRadio: arrancando…","Miami YTRadio: starting…"));
 int lock=bind_socket(SOCK_DGRAM,9118,true);
 if(lock<0){ /* an older instance runs: ask it to quit (UDP 9112) and take over, so sending the payload again updates it */
  int s=socket(AF_INET,SOCK_DGRAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(9112);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  for(int i=0;i<50&&lock<0;i++){if(s>=0&&i%10==0)sendto(s,"quit",4,0,(sockaddr*)&a,sizeof a);wait_ms(100);lock=bind_socket(SOCK_DGRAM,9118,true);}
  if(s>=0)close(s);if(lock<0){radio_notify(L("Miami YTRadio: ya hay otra copia abierta y no se cerró (UDP 9118). Reinicia la PS5 y envíalo de nuevo.","Miami YTRadio: another copy is running and did not close (UDP 9118). Restart the PS5 and send it again."));return 1;}
 }int udp=-1,server=-1;for(int i=0;i<50&&(udp<0||server<0);i++){if(udp<0)udp=bind_socket(SOCK_DGRAM,9112,true);if(server<0)server=bind_socket(SOCK_STREAM,9201,false);if(udp<0||server<0)wait_ms(100);}if(udp<0||server<0){radio_notify(udp<0?L("Miami YTRadio: el puerto UDP 9112 está ocupado (¿otro payload?). Reinicia la PS5 y envíalo de nuevo.","Miami YTRadio: UDP port 9112 is busy (another payload?). Restart the PS5 and send it again."):L("Miami YTRadio: el puerto TCP 9201 está ocupado (¿otro payload?). Reinicia la PS5 y envíalo de nuevo.","Miami YTRadio: TCP port 9201 is busy (another payload?). Restart the PS5 and send it again."));return 2;}if(listen(server,8)){radio_notify(L("Miami YTRadio: no se pudo abrir el puerto 9201.","Miami YTRadio: could not open port 9201."));return 3;}
 mkdir(ROOT,0777);mkdir("/data/vi-ytm/radio",0777);yt::log::open("/data/vi-ytm/radio.log");curl_global_init(CURL_GLOBAL_DEFAULT);state_=L("Preparando radio","Getting the radio ready");load_settings();account_init("/data/vi-ytm/auth.json");
 yt::log::line("Miami YTRadio: HTTP 9201, radio-only, native HTTPS and audio");
 pthread_t game;pthread_create(&game,nullptr,radio_game_run,nullptr);std::thread(player).detach();std::thread([]{wait_ms(20000);playlists_refresh();}).detach();   /* the account's playlists, for R2 / L2 held */if(access("/data/vi-ytm/icon-off.txt",F_OK)!=0)std::thread(icon_worker).detach();   /* vi-ytm 1.0.6: the wheel icon follows what plays (each picture keeps its own use count, so the game never frees it); icon-off.txt turns it off */std::thread(controls,udp).detach();std::thread(announce).detach();std::thread([]{wait_ms(15000);net_probe();}).detach();   /* vi-ytm 2.1: a DNS block is told at start, before the first song fails */std::thread([]{home_app_install(9201);}).detach();
 for(;;){int client=accept(server,nullptr,nullptr);if(client>=0){request(client);close(client);}else wait_ms(50);}
}
