#pragma once
#include <QtWidgets>
#include <QtNetwork>
#include <windows.h>
#include <wtsapi32.h>
#include <xinput.h>
#include <functional>

namespace Luna39 {
inline QString category(QString exe,QString rules){
 exe=exe.toLower();exe.remove(QRegularExpression("\\.exe$"));
 for(auto line:rules.split('\n')){
  auto p=line.split('=');
  if(p.size()==2 && p[0].trimmed().toLower().remove(QRegularExpression("\\.exe$"))==exe)
    return p[1].trimmed().left(32);
 }
 static const QMap<QString,QString> groups={
 {"编程","code|devenv|pycharm64|idea64|clion64|cursor|codeblocks"},
 {"文档办公","winword|excel|wps|et|wpp|powerpnt|onenote"},
 {"阅读","acrord32|acrobat|sumatrapdf|foxitpdfreader"},
 {"浏览器","msedge|chrome|firefox|brave|vivaldi"},
 {"AI 对话","chatgpt|claude|deepseek"},
 {"游戏","yuanshen|genshinimpact|helldivers2|starrail|league of legends|cs2"},
 {"B站客户端","哔哩哔哩|bilibilipc|bilibili"},
 {"视频","vlc|potplayermini64|mpv"},
 {"音乐应用","cloudmusic|qqmusic|spotify|kugou"},
 {"社交","qq|wechat|weixin|tim|discord"}};
 for(auto it=groups.begin();it!=groups.end();++it)if(it.value().split('|').contains(exe))return it.key();
 return {};
}
inline bool biliPage(const QString& title){
 static const QRegularExpression site(R"((?:^|[_|｜-]) *(?:哔哩哔哩|bilibili)(?:[ _|｜-]|$))",QRegularExpression::CaseInsensitiveOption);
 return title.contains(site);
}
inline QString mediaSource(QString id){
 id=QFileInfo(id).fileName().toLower();
 if(id.endsWith(".exe"))id.chop(4);
 if(id=="哔哩哔哩"||id=="bilibili"||id=="bilibilipc"||id.startsWith("bilibilipc!")||id.startsWith("bilibiliinc."))return "bilibili";
 if(id.startsWith("microsoft.microsoftedge_")||id.startsWith("msedge."))return "msedge";
 if(id.startsWith("chrome."))return "chrome";
 if(id.startsWith("mozilla.firefox_"))return "firefox";
 return id;
}
enum class VideoState { NoneDetected, Player, MatchedPage, PossiblePage };
struct Playback {
 QMultiMap<QString,QString> sources;
 void add(const QString& app,const QString& track){
  const auto id=mediaSource(app);
  if(!id.isEmpty())sources.insert(id,track.simplified().toCaseFolded());
 }
 VideoState video(const QString& exe,const QString& group,const QString& windowTitle)const{
  const auto id=mediaSource(exe);
  if(group.isEmpty()||id.isEmpty()||!sources.contains(id))return VideoState::NoneDetected;
  const auto kind=category(exe,{});
  if(kind=="音乐应用")return VideoState::NoneDetected;
  if(kind!="浏览器"){
   if(id=="bilibili"||kind=="视频"||group=="视频")return VideoState::Player;
   return VideoState::NoneDetected;
  }
  // Require a video-style page title, not merely a Bilibili homepage or search.
  static const QRegularExpression suffix(R"(\s*[_|｜-]\s*(?:哔哩哔哩|bilibili)(?:[ _|｜-]|$))",
                                        QRegularExpression::CaseInsensitiveOption);
  auto page=windowTitle.simplified().toCaseFolded();
  auto marker=suffix.match(page);
  if(!marker.hasMatch())return VideoState::NoneDetected;
  auto name=page.left(marker.capturedStart()).trimmed();
  if(name.isEmpty()||biliPage(name)||name.contains("搜索")||name.endsWith("的个人空间")||
     name=="首页"||name=="动态"||name=="历史记录"||name=="我的收藏")return VideoState::NoneDetected;
  bool hasTitle=false;
  for(const auto& track:sources.values(id)){
   if(track.isEmpty())continue;
   hasTitle=true;
   auto base=track.section(suffix,0,0).trimmed();
   if(base==name)return VideoState::MatchedPage;
  }
  return hasTitle?VideoState::NoneDetected:VideoState::PossiblePage;
 }
};
inline bool listed(QString list,QString exe){
 return !exe.isEmpty()&&list.toLower().split(QRegularExpression("[,，;；\\s]+"),Qt::SkipEmptyParts).contains(exe.toLower());
}
inline bool range(int h,int a,int b){return a<b?h>=a&&h<b:h>=a||h<b;}
inline bool allowed(qint64 now,qint64 last,qint64 same,int cooldown,int daily,int hourly,int dmax,int hmax){
 return now-last>=cooldown && now-same>=7200 && daily<dmax && hourly<hmax;
}
struct Activity {
 QString active,candidate; qint64 since=0,start=0;
 QString previous; qint64 ended=0;
 QString recent(qint64 now){
  if(now<ended||now-ended>=900)previous.clear();
  return previous;
 }
 bool see(QString cat,qint64 now,int delay){
  recent(now);
  if(cat!=candidate){candidate=cat;start=now;}
  if(now-start<delay||cat==active)return false;
  previous=(!cat.isEmpty()&&start-since>=60)?active:QString();
  ended=start;
  active=cat;since=start;return !active.isEmpty();
 }
};
inline QString process(HWND w){
 DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(!pid||pid==GetCurrentProcessId())return {};
 HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!p)return {};
 wchar_t buf[2048];DWORD n=2048;
 QString result;
 if(QueryFullProcessImageNameW(p,0,buf,&n)) result=QFileInfo(QString::fromWCharArray(buf,n)).fileName().toLower();
 CloseHandle(p);return result;
}
inline bool fullscreen(HWND w){
 if(!w||w==GetShellWindow()||w==GetDesktopWindow()||IsIconic(w))return false;
 wchar_t c[128]={};GetClassNameW(w,c,128);
 if(QStringList{"Progman","WorkerW","Shell_TrayWnd"}.contains(QString::fromWCharArray(c)))return false;
 RECT r;MONITORINFO m={sizeof(m)};
 if(!GetWindowRect(w,&r)||!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m))return false;
 auto a=m.rcMonitor;
 return r.left<=a.left&&r.top<=a.top&&r.right>=a.right&&r.bottom>=a.bottom&&!IsZoomed(w);
}
inline bool pad(){
 using Fn=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
 static auto fn=(Fn)GetProcAddress(LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"XInputGetState");
 if(!fn)return false;
 for(int i=0;i<4;i++){XINPUT_STATE st={};if(fn(i,&st))continue;auto g=st.Gamepad;
 if(g.wButtons||g.bLeftTrigger>30||g.bRightTrigger>30||abs(g.sThumbLX)>8000||abs(g.sThumbLY)>8000||abs(g.sThumbRX)>9000||abs(g.sThumbRY)>9000)return true;}
 return false;
}
}
class Companions: public QObject,public QAbstractNativeEventFilter {
public:
 QWidget* host;
 QSettings s;QTimer tick;QProcess media;QNetworkAccessManager net;
 QPointer<QNetworkReply> pending;
 std::function<bool()> busy;
 std::function<void(QString,QString,QUrl)> present;
 QString greeting,title,playing,reading,mediaState,reason,notice;
 Luna39::Playback playback,incoming;
 Luna39::Activity activity;
 qint64 lastScan=0,lastMedia=0,lastCheck=0,lastStep=0,lastUser=0,lastPad=0,awayStart=0,returned=0,absence=0,eventAt=0,boot=0;
 qint64 observedAt=0;
 QString observedExe,observedGroup;
 void ledger(const QJsonObject &data){
  if(qApp->arguments().contains("--check-planner"))return;
  QNetworkRequest req(QUrl("http://127.0.0.1:8000/life"));
  req.setRawHeader("X-Luna-Desktop","1");
  req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
  req.setTransferTimeout(5000);
  auto *r=net.post(req,QJsonDocument(data).toJson(QJsonDocument::Compact));
  connect(r,&QNetworkReply::finished,r,&QObject::deleteLater);
 }
 void recordWindow(qint64 n,QString exe,QString cat){
  LASTINPUTINFO li={sizeof(li)};
  if(!on("apps")||!on("activityHistory")||locked||awayStart||cat.isEmpty()||!GetLastInputInfo(&li)
      || (GetTickCount()-li.dwTime)/1000>=DWORD(num("awayMin",5)*60)){
    observedAt=0;return;
  }
  if(observedAt&&observedExe==exe&&observedGroup==cat&&n-observedAt>0&&n-observedAt<=num("interval",5)+4)
    ledger({{"action","segment"},{"kind","应用"},{"title",cat},{"exe",exe},{"start",observedAt},{"seconds",n-observedAt}});
  observedAt=n;observedExe=exe;observedGroup=cat;
 }
 bool plannerBusy=false;
 bool quiet=false,hidden=false,waiting=false,locked=false,registered=false,unanswered=false,first=false;
 enum GameMode { OpeningOnly, Silent, Normal };
 int gameMode(){return num("gameMode",OpeningOnly);}
 QSet<DWORD> seenGames;
 int generation=0;
 const QStringList keys={"apps","title","media","away","clock","talk","dnd"};
 const QStringList names={"应用感知","窗口标题感知","媒体播放感知","离开感知","时间感知增强","主动对话","智能免打扰"};
 explicit Companions(QWidget* w):QObject(w),host(w){
  s.beginGroup("companions39");
  migrateClasses();
  net.setProxy(QNetworkProxy::NoProxy);
  boot=now();lastUser=boot;
  connect(&tick,&QTimer::timeout,this,[this]{step();});
  connect(&media,&QProcess::readyReadStandardOutput,this,[this]{
   while(media.canReadLine()){
    auto line=media.readLine().trimmed();
    if(!on("media")||locked)continue;
    if(line=="."||line.startsWith("!")){
     lastMedia=now();waiting=false;playing=reading;reading.clear();
     playback.sources.swap(incoming.sources);
     incoming.sources.clear();
     mediaState=playing.isEmpty()?"未发现播放中的系统媒体":playing;
     if(line.startsWith("!")){
      mediaState=line=="!denied"?"系统媒体访问被拒绝 (0x80070005)":"系统媒体会话不可用";
      if(!playing.isEmpty())mediaState+="，音频活动："+playing;
     }
    }else{
     auto fields=line.split('|');if(fields.size()!=3)continue;
     auto read=[&](int i){return QString::fromUtf8(QByteArray::fromBase64(fields[i])).simplified().left(75);};
     auto app=QFileInfo(QString::fromUtf8(QByteArray::fromBase64(fields[0]))).fileName();
     if(Luna39::listed(str("mediaExclude"),app))continue;
     auto track=on("details")?read(1):QString();
     incoming.add(app,track);
     if(!reading.isEmpty())reading+="、";
     auto kind=Luna39::category(app,{});
     if(kind=="浏览器")reading+=app+"（浏览器媒体）";
     else if(kind=="B站客户端"||app.contains("BiliBiliPC",Qt::CaseInsensitive))reading+="B站客户端";
     else reading+=app;
     if(!track.isEmpty())reading+=" "+track+" "+read(2);
     reading=reading.left(240);
    }
   }
  });
  connect(&media,&QProcess::errorOccurred,this,[this]{waiting=false;playing.clear();playback.sources.clear();incoming.sources.clear();mediaState="媒体组件不可用";});
 }
 ~Companions(){stopLookup();if(registered)WTSUnRegisterSessionNotification(HWND(hostId));qApp->removeNativeEventFilter(this);stopMedia();}
 WId hostId=0;
 static qint64 now(){return QDateTime::currentSecsSinceEpoch();}
 QString today(){return QDate::currentDate().toString(Qt::ISODate);}
 bool on(QString k,bool def=false){return s.value(k,def).toBool();}
 int num(QString k,int def=0){return s.value(k,def).toInt();}
 QString str(QString k){return s.value(k).toString();}
 qint64 stamp(QString k){return s.value(k).toLongLong();}
 void cancel(){++generation;if(pending){auto p=pending;pending=nullptr;p->abort();}}
 void stopMedia(){
  if(media.state()!=QProcess::NotRunning){
   media.kill();
   media.waitForFinished(500);
  }
  if(media.isOpen())media.readAllStandardOutput();
  playback.sources.clear();incoming.sources.clear();
  reading.clear();playing.clear();waiting=false;mediaState.clear();lastMedia=0;
 }
 void user(){
  cancel();lastUser=now();unanswered=false;greeting.clear();reason.clear();
  first=false;if(on("clock")&&on("elapsed",true))s.setValue("lastChat",lastUser);
 }
 void reload(){
  activity.previous.clear();observedAt=0;tick.stop();stopLookup();sampledExe.clear();cancel();reason.clear();lastScan=0;lastCheck=now();
  bool enabled=on("apps")&&on("autoClassify");
  if(enabled&&!wasAutoEnabled)importKnownWindows();
  wasAutoEnabled=enabled;
  if(!on("apps")){activity={};seenGames.clear();}
  if(!on("title"))title.clear();
  if(!on("media"))stopMedia();
  if(!on("talk")){greeting.clear();notice.clear();unanswered=false;}
  if(!on("away"))awayStart=absence=returned=lastPad=lastStep=0;
  bool listen=(on("apps")&&on("activityHistory"))||on("away")||on("talk")||on("dnd");
  if(listen&&!registered){
   hostId=host->winId();registered=WTSRegisterSessionNotification(HWND(hostId),NOTIFY_FOR_THIS_SESSION);
   if(registered)qApp->installNativeEventFilter(this);
  }
  if(!listen)locked=false;
  if(!listen&&registered){WTSUnRegisterSessionNotification(HWND(hostId));qApp->removeNativeEventFilter(this);registered=locked=false;}
  if(on("clock")){if(str("seen")!=today()){first=now()-boot<180;s.setValue("seen",today());}}
  else first=false;
  if(!on("dnd"))applyQuiet(false);
  for(auto k:keys)if(on(k)){tick.start(2000);step();break;}
 }
 bool nativeEventFilter(const QByteArray&,void* msg,qintptr*)override{
  auto m=static_cast<MSG*>(msg);
  if(m->message==WM_WTSSESSION_CHANGE){
   if(m->wParam==WTS_SESSION_LOCK){locked=true;activity={};observedAt=0;cancel();stopMedia();if(on("away")&&on("locks",true)&&!awayStart)awayStart=now();}
   if(m->wParam==WTS_SESSION_UNLOCK){locked=false;if(on("away"))back(now());}
  }
  return false;
 }
 void queue(QString r){
  if(!on("talk")||locked||(quiet&&num("policy",1)!=0))return;
  if(reason=="用户返回"&&now()-eventAt<=120)return;
  reason=r;eventAt=now();
 }
 void back(qint64 n){
  if(!awayStart)return;
  auto t=n-awayStart;awayStart=0;
  if(t<num("awayMin",5)*60)return;
  absence=t;returned=n;
  if(!on("cross",true)&&QDateTime::fromSecsSinceEpoch(n-t).date()!=QDate::currentDate())return;
  if(QRandomGenerator::global()->bounded(100)<num("chance",45))queue("用户返回");
 }
 void applyQuiet(bool active){
  quiet=active;
  if(quiet&&num("policy",1)!=0){if(pending)cancel();reason.clear();}
  bool hide=active&&num("policy",1)==2;
  if(hide&&!hidden&&host->isVisible()&&!QApplication::activeModalWidget()){host->hide();hidden=true;}
  if(!hide&&hidden){hidden=false;host->setAttribute(Qt::WA_ShowWithoutActivating);host->show();}
 }
 void gameStart(DWORD pid,qint64 n){
  if(!pid||seenGames.contains(pid)||!on("talk"))return;
  seenGames.insert(pid);
  if(plannerBusy||gameMode()!=OpeningOnly||locked||awayStart||busy())return;
  if(quiet&&num("policy",1)!=0)return;
  if(lastUser!=boot&&n-lastUser<90)return;
  if(n-stamp("last")<cooldown())return;
  lastOpening=n;
  const QStringList lines={"好好玩吧，朝日。我就在这里。","尽管去玩吧，朝日。待会儿再来陪我。","朝日，玩得开心些。"};
  greeting=lines[openingIndex++%lines.size()];
  unanswered=true;
  present(greeting,"<E:smile>",QUrl());
 }
 qint64 lastOpening=0;
 int openingIndex=0;
 bool wasAutoEnabled=false;
 QPointer<QNetworkReply> lookup;
 QString sampledExe,lookupStatus;
 QHash<QString,qint64> retryAfter;
 qint64 nextLookup=0;
 void stopLookup(){
  if(scanner){
   auto worker=scanner.data();
   scanner=nullptr;
   worker->kill();
   worker->deleteLater();
  }
  batchQueue.clear();
  batching=false;
  if(lookup){
   auto reply=lookup;
   lookup=nullptr;
   reply->abort();
  }
  lookupStatus.clear();
 }
 QString knownGroup(const QString& exe){
  if(exe.isEmpty()||Luna39::listed(str("exclude"),exe))return {};
  if(s.value("skippedApps").toStringList().contains(exe))return {};
  return Luna39::category(exe,str("rules"));
 }
 QPointer<QPlainTextEdit> ruleEditor;
 bool addClassification(QString exe,QString group){
  exe=exe.toLower();
  if(!exe.endsWith(".exe")||group.isEmpty()||ruleKeys(str("rules")).contains(exe))return false;
  if(s.value("skippedApps").toStringList().contains(exe)||Luna39::listed(str("exclude"),exe))return false;
  auto text=str("rules");
  auto line=exe+"="+group;
  if(!text.isEmpty()&&!text.endsWith('\n'))text+='\n';
  s.setValue("rules",text+line);
  if(ruleEditor){
   QTextCursor end(ruleEditor->document());
   end.movePosition(QTextCursor::End);
   end.insertText((ruleEditor->toPlainText().isEmpty()||ruleEditor->toPlainText().endsWith('\n')?QString():QString("\n"))+line);
  }
  return true;
 }
 void importKnownWindows(){
  if(!on("apps")||!on("autoClassify"))return;
  QSet<QString> programs;
  EnumWindows([](HWND window,LPARAM data)->BOOL{
   if(IsWindowVisible(window)&&!GetWindow(window,GW_OWNER)&&GetWindowTextLengthW(window)>0)
    reinterpret_cast<QSet<QString>*>(data)->insert(Luna39::process(window));
   return TRUE;
  },reinterpret_cast<LPARAM>(&programs));
  for(const auto& exe:programs)addClassification(exe,Luna39::category(exe,{}));
 }
 void migrateClasses(){
  if(!s.contains("classified"))return;
  auto old=s.value("classified").toMap();
  for(auto it=old.cbegin();it!=old.cend();++it)addClassification(it.key(),it.value().toString());
  s.sync();
  if(s.status()==QSettings::NoError)s.remove("classified");
 }
 static QSet<QString> ruleKeys(QString rules){
  QSet<QString> keys;
  for(auto line:rules.split('\n')){
   auto name=line.section('=',0,0).trimmed().toLower();
   if(name.isEmpty()||!line.contains('='))continue;
   if(!name.endsWith(".exe"))name+=".exe";
   keys.insert(name);
  }
  return keys;
 }
 void recordDeletions(const QString& text){
  auto before=ruleKeys(str("rules"));
  auto after=ruleKeys(text);
  auto skipped=s.value("skippedApps").toStringList();
  for(auto exe:before-after)if(!skipped.contains(exe))skipped.append(exe);
  for(auto exe:after)skipped.removeAll(exe);
  s.setValue("skippedApps",skipped);
 }
 bool unknownForeground(const QString& exe){
  return on("apps")&&(exe!=sampledExe||knownGroup(exe).isEmpty());
 }
 QUrl batchEndpoint{"http://127.0.0.1:8000/companion/classify-batch"};
 QPointer<QProcess> scanner;
 QStringList batchQueue;
 bool batching=false;
 int added=0,uncertain=0;
 static QStringList installedPrograms(){
  QSet<QString> names;
  auto collect=[&](QString path){
   path=path.trimmed().remove('"');
   if(path.size()<7||path.at(1)!=':'||!path.endsWith(".exe",Qt::CaseInsensitive))return;
   QFileInfo file(path);
   auto exe=file.fileName().toLower();
   static const QRegularExpression skip("unins|卸载|setup|helper|update|launcher|crash|^luna_diary[.]exe$");
   if(exe.size()>128||exe.contains(skip)||exe.contains('=')||!file.isFile())return;
   if(file.absoluteFilePath().startsWith(QDir::fromNativeSeparators(qEnvironmentVariable("SystemRoot"))+"/",Qt::CaseInsensitive))return;
   names.insert(exe);
  };
  for(auto hive:{"HKEY_LOCAL_MACHINE","HKEY_CURRENT_USER"}){
   for(auto branch:{"SOFTWARE","SOFTWARE/WOW6432Node"}){
    QString base=QString("%1/%2/Microsoft/Windows/CurrentVersion/").arg(hive,branch);
    QSettings uninstall(base+"Uninstall",QSettings::NativeFormat);
    for(auto key:uninstall.childGroups()){
     if(uninstall.value(key+"/DisplayName").toString().isEmpty()||uninstall.value(key+"/SystemComponent").toInt())continue;
     auto icon=uninstall.value(key+"/DisplayIcon").toString();
     collect(icon.remove(QRegularExpression(", *-?[0-9]+$")));
    }
    QSettings apps(base+"App Paths",QSettings::NativeFormat);
    for(auto key:apps.childGroups())collect(apps.value(key+"/Default").toString());
   }
  }
  for(auto base:{qEnvironmentVariable("ProgramData"),qEnvironmentVariable("APPDATA")}){
   if(base.isEmpty())continue;
   QDirIterator links(base+"/Microsoft/Windows/Start Menu/Programs",{"*.lnk"},QDir::Files,QDirIterator::Subdirectories);
   while(links.hasNext()){
    collect(QFileInfo(links.next()).symLinkTarget());
   }
  }
  auto result=names.values();
  result.sort();
  return result;
 }
 void startBatch(){
  if(!on("apps")||!on("autoClassify")||batching)return;
  stopLookup();
  batching=true;
  added=uncertain=0;
  lookupStatus="正在扫描安装记录和开始菜单";
  auto worker=new QProcess(this);
  scanner=worker;
  worker->setStandardErrorFile(QProcess::nullDevice());
  connect(worker,&QProcess::errorOccurred,this,[this,worker]{
   if(scanner!=worker)return;
   scanner=nullptr;
   batching=false;
   lookupStatus="扫描失败，请重试";
   worker->deleteLater();
  });
  connect(worker,&QProcess::finished,this,[this,worker](int code,QProcess::ExitStatus status){
   worker->deleteLater();
   if(scanner!=worker)return;
   scanner=nullptr;
   auto data=QJsonDocument::fromJson(worker->readAllStandardOutput());
   if(code||status!=QProcess::NormalExit||!data.isArray()){
    batching=false;
    lookupStatus="扫描失败，请重试";
    return;
   }
   auto files=data.array().toVariantList();
   auto existing=ruleKeys(str("rules"));
   auto skipped=s.value("skippedApps").toStringList();
   for(auto item:files){
    auto exe=item.toString();
    if(existing.contains(exe)||skipped.contains(exe)||Luna39::listed(str("exclude"),exe))continue;
    auto group=Luna39::category(exe,{});
    if(group.isEmpty())batchQueue.append(exe);
    else if(addClassification(exe,group))++added;
   }
   nextBatch();
  });
  QTimer::singleShot(30000,worker,[worker]{
   if(worker->state()!=QProcess::NotRunning)worker->kill();
  });
  worker->start(QCoreApplication::applicationFilePath(),{"--installed-programs"});
 }
 void nextBatch(){
  if(!batching)return;
  int count=str("lookupDate")==today()?num("lookupCount"):0;
  if(batchQueue.isEmpty()||count>=30){
   lookupStatus=QString("已添加 %1 个，未确定 %2 个，待查询 %3 个").arg(added).arg(uncertain).arg(batchQueue.size());
   batching=false;
   batchQueue.clear();
   s.sync();
   lastScan=0;
   return;
  }
  QStringList names;
  while(!batchQueue.isEmpty()&&names.size()<12)names<<batchQueue.takeFirst();
  lookupStatus=QString("批量识别中，剩余 %1 个").arg(names.size()+batchQueue.size());
  s.setValue("lookupDate",today());
  s.setValue("lookupCount",count+1);
  QNetworkRequest request{batchEndpoint};
  request.setRawHeader("X-Luna-Desktop","1");
  request.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
  request.setTransferTimeout(42000);
  auto reply=net.post(request,QJsonDocument(QJsonObject{{"names",QJsonArray::fromStringList(names)}}).toJson());
  lookup=reply;
  connect(reply,&QNetworkReply::finished,this,[this,reply,names]{
   reply->deleteLater();
   if(reply!=lookup)return;
   lookup=nullptr;
   if(reply->error()){
    batching=false;
    batchQueue.clear();
    lookupStatus="批量查询失败，已保存之前的结果，可重新扫描";
    return;
   }
   auto result=QJsonDocument::fromJson(reply->readAll()).object();
   for(auto exe:names){
    auto group=result.value(exe).toString();
    if(group.isEmpty()){++uncertain;retryAfter[exe]=now()+86400;}
    else if(addClassification(exe,group))++added;
   }
   nextBatch();
  });
 }
 void classify(const QString& exe,qint64 n){
  if(!on("apps")||!on("autoClassify")||batching||lookup||n<nextLookup||n<retryAfter.value(exe))return;
  if(s.value("skippedApps").toStringList().contains(exe))return;
  if(!exe.endsWith(".exe")||exe.size()>128||Luna39::listed(str("exclude"),exe))return;
  if(Luna39::listed("explorer.exe searchhost.exe startmenuexperiencehost.exe taskmgr.exe applicationframehost.exe",exe))return;
  int count=str("lookupDate")==today()?num("lookupCount"):0;
  if(count>=30){lookupStatus="今日自动分类查询已达上限";return;}
  s.setValue("lookupDate",today());
  s.setValue("lookupCount",count+1);
  nextLookup=n+10;
  QNetworkRequest req(QUrl("http://127.0.0.1:8000/companion/classify"));
  req.setRawHeader("X-Luna-Desktop","1");
  req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
  req.setTransferTimeout(18000);
  auto reply=net.post(req,QJsonDocument(QJsonObject{{"exe",exe}}).toJson());
  lookup=reply;
  lookupStatus="正在查询 "+exe;
  connect(reply,&QNetworkReply::finished,this,[this,reply,exe]{
   reply->deleteLater();
   if(reply!=lookup)return;
   lookup=nullptr;
   if(reply->error()){
    retryAfter[exe]=now()+600;
    lookupStatus="分类服务暂不可用";
    return;
   }
   auto group=QJsonDocument::fromJson(reply->readAll()).object().value("category").toString();
   if(group.isEmpty()){
    retryAfter[exe]=now()+86400;
    lookupStatus=exe+" 未确定，已跳过";
    return;
   }
   if(addClassification(exe,group))lookupStatus=exe+" → "+group;
   lastScan=0;
  });
 }
 void scan(HWND w,qint64 n){
  using namespace Luna39;
  auto exe=process(w);
  DWORD pid=0;GetWindowThreadProcessId(w,&pid);
  if(pid==GetCurrentProcessId())return;
  if(on("title")){
   title.clear();
   if(!exe.isEmpty()&&!listed(str("titleExclude"),exe)){
    wchar_t b[161]={};GetWindowTextW(w,b,161);title=QString::fromWCharArray(b).simplified();
   }
  }
  if(on("apps")){
   sampledExe=exe;
   auto current=knownGroup(exe);
   if(on("autoClassify")&&!current.isEmpty()&&addClassification(exe,current))
    lookupStatus=exe+" → "+current+"（本机匹配）";
   if(current.isEmpty()){
    if(pending)cancel();
    reason.clear();
    first=false;
    observedAt=0;activity.see({},n,num("delay",60));
    classify(exe,n);
    return;
   }
   if(current=="浏览器"&&on("title")&&biliPage(title))current="B站网页";
   recordWindow(n,exe,current);
   if(reason=="活动变化"&&current!=activity.active)reason.clear();
   if(current=="游戏"&&gameMode()==Normal)seenGames.insert(pid);
   if(current=="游戏"&&gameMode()!=Normal){
    if(pending)cancel();
    reason.clear();
    first=false;
    if(GetForegroundWindow()==w)gameStart(pid,n);
   }
   if(activity.see(current,n,num("delay",60))&&(current!="游戏"||gameMode()==Normal))queue("活动变化");
  }
 }

 void step(){
  using namespace Luna39;
  qint64 n=now();
  activity.recent(n);
  HWND w=(on("apps")||on("title")||on("dnd"))?GetForegroundWindow():nullptr;
  if(on("dnd")){
   int hour=QTime::currentTime().hour();
   bool active=stamp("pause")>n||(on("schedule")&&range(hour,num("from",23),num("to",8)))||
    (on("full",true)&&fullscreen(w))||(!str("silent").isEmpty()&&listed(str("silent"),process(w)));
   applyQuiet(active);
  }
  if(on("clock")&&str("seen")!=today()){
   s.setValue("seen",today());
   first=false;
   if(reason=="首次见面")reason.clear();
  }
  if(lastStep&&n-lastStep>=num("awayMin",5)*60&&on("away")&&on("locks",true)&&!locked){
   if(!awayStart)awayStart=lastStep;
   back(n);
  }
  lastStep=n;
  if(locked)return;
  if((on("apps")||on("title"))&&n-lastScan>=num("interval",5)){lastScan=n;scan(w,n);}
  if(on("media")){
   int seconds=qBound(5,num("poll",10),60);
   if(media.state()!=QProcess::NotRunning&&n-lastMedia>seconds+8)stopMedia();
   if(media.state()==QProcess::NotRunning&&(!lastMedia||n-lastMedia>=seconds)){
    lastMedia=n;
    waiting=true;
    reading.clear();
    incoming.sources.clear();
    mediaState="正在连接系统媒体";
    QStringList args{QString::number(QCoreApplication::applicationPid()),QString::number(seconds),
                     on("details")?"details":"status"};
    media.start(QCoreApplication::applicationDirPath()+"/LunaMedia.exe",args,QIODevice::ReadOnly);
   }
  }
  if(on("away")){
   LASTINPUTINFO li={sizeof(li)};
   if(GetLastInputInfo(&li)){
    qint64 idle=qMin<qint64>((GetTickCount()-li.dwTime)/1000,n-boot);
    if(on("controller",true)&&pad())lastPad=n;
    if(!playing.isEmpty()||n-lastPad<15){awayStart=0;if(!playing.isEmpty())lastPad=n;}
    else if(idle<5)back(n);
    else if(!awayStart&&qMin(idle,n-lastPad)>=num("awayMin",5)*60)awayStart=n-qMin(idle,n-lastPad);
   }
  }
  if(first&&n-boot>180)first=false;
  if(!on("talk")||n-lastCheck<10)return;
  if(gaming()||(on("apps")&&unknownForeground(Luna39::process(w)))){
   reason.clear();
   return;
  }
  lastCheck=n;
  if(!reason.isEmpty()&&n-eventAt>120)reason.clear();
  if(reason.isEmpty()&&first&&n-boot<180)queue("首次见面");
  if(reason.isEmpty()&&!activity.active.isEmpty()&&n-activity.since>=2700&&n-stamp("kind/持续活动")>=7200)queue("持续活动");
  if(reason.isEmpty()&&n-lastUser>=num("cool",30)*60)queue("久未交谈");
  if(reason.isEmpty()||blocked()||pending||n-lastUser<90)return;
  if(on("away")&&returned&&n-returned<90&&reason!="用户返回")return;
  auto r=reason;
  if(!allowed(n,qMax(lastOpening,stamp("last")),stamp("kind/"+r),cooldown(),daily(),hourly(),num("dayMax",8),num("hourMax",2)))return;
  if(n-stamp("trial/"+r)<300)return;
  s.setValue("trial/"+r,n);reason.clear();
  if(r=="首次见面")first=false;
  if(r!="用户返回"&&QRandomGenerator::global()->bounded(100)>=num("freq",20))return;
  send(r);
 }
 int daily(){return str("date")==today()?num("count"):0;}
 int hourly(){int i=0;for(auto t:s.value("hours").toStringList())if(now()-t.toLongLong()<3600)++i;return i;}
 int cooldown(){return num("cool",30)*60*(unanswered&&on("slow",true)?2:1);}
 bool gaming(){return gameMode()!=Normal&&on("apps")&&(activity.active=="游戏"||activity.candidate=="游戏");}
 bool blocked(){
  if(plannerBusy||!on("talk")||locked||awayStart||(quiet&&num("policy",1)!=0)||busy())return true;
  if(gaming()||(on("apps")&&unknownForeground(Luna39::process(GetForegroundWindow()))))return true;
  return videoState()!=Luna39::VideoState::NoneDetected;
 }
 Luna39::VideoState videoState(){
  if(!on("apps")||!on("media")||sampledExe.isEmpty())return Luna39::VideoState::NoneDetected;
  return playback.video(sampledExe,knownGroup(sampledExe),on("title")?title:QString());
 }
 QString videoSummary(){
  using Luna39::VideoState;
  switch(videoState()){
   case VideoState::Player:return Luna39::mediaSource(sampledExe)=="bilibili"?"B站客户端有播放信号":"前台视频应用有播放信号";
   case VideoState::MatchedPage:return "B站网页与正在播放的媒体标题匹配";
   case VideoState::PossiblePage:return "B站视频页所在浏览器有音频，无法确认具体标签页";
   default:return {};
  }
 }
 QString context(bool chat=false){
  QStringList lines;
  if(on("apps")&&!knownGroup(sampledExe).isEmpty()&&!activity.active.isEmpty())lines<<"近期主要活动（推测） "+activity.active+QString("，约 %1 分钟").arg((now()-activity.since)/60);
  if(on("apps")&&!knownGroup(sampledExe).isEmpty()&&!sampledExe.isEmpty())lines<<"上次采样程序 "+sampledExe.left(100);
  if(chat&&on("apps")&&!knownGroup(sampledExe).isEmpty()&&!activity.recent(now()).isEmpty())lines<<"上一项活动分类 "+activity.previous;
  if(on("title")&&!title.isEmpty())lines<<"上次采样窗口标题 "+title;
  if(on("media")&&!playing.isEmpty())lines<<"播放中 "+playing;
  const auto video=videoSummary();
  if(!video.isEmpty())lines<<video;
  else if(on("apps")&&on("media")&&!knownGroup(sampledExe).isEmpty()&&
          (Luna39::mediaSource(sampledExe)=="bilibili"||
           (on("title")&&Luna39::category(sampledExe,{})=="浏览器"&&Luna39::biliPage(title))))
   lines<<"仅识别到B站窗口，未确认视频播放";
  if(on("away")){
   if(awayStart)lines<<"当前空闲";
   else if(returned&&now()-returned<300)lines<<QString("刚返回，离开约 %1 分钟").arg(absence/60);
   else lines<<"未检测到长时间空闲";
  }
  if(on("clock")){
   auto d=QDateTime::currentDateTime();
   lines<<QLocale(QLocale::Chinese).toString(d,on("weekday",true)?"yyyy-MM-dd dddd HH:mm":"yyyy-MM-dd HH:mm");
   if(first)lines<<"今日首次见面";
   if(on("elapsed",true)&&stamp("lastChat"))lines<<QString("距上次交谈 %1 分钟").arg((now()-stamp("lastChat"))/60);
  }
  return lines.join("\n");
 }
 void send(QString r){
  auto n=now();int count=daily();
  QStringList hours;for(auto t:s.value("hours").toStringList())if(n-t.toLongLong()<3600)hours<<t;
  hours<<QString::number(n);s.setValue("hours",hours);s.setValue("date",today());s.setValue("count",count+1);
  s.setValue("last",n);s.setValue("kind/"+r,n);
  QJsonObject data{{"reason",r},{"allow_game",gameMode()==Normal},{"environment",context()},{"recall",on("recall")},{"prompt_version",QSettings().value("prompt_version_38","1.3").toString()}};
  QNetworkRequest req(QUrl("http://127.0.0.1:8000/companion/visit"));
  req.setRawHeader("X-Luna-Desktop","1");req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
  req.setTransferTimeout(24000);
  auto reply=net.post(req,QJsonDocument(data).toJson());pending=reply;int gen=generation;
  notice="等待回复";
  connect(reply,&QNetworkReply::finished,this,[this,gen,reply]{
   reply->deleteLater();if(gen!=generation)return;pending=nullptr;
   auto obj=QJsonDocument::fromJson(reply->readAll()).object();
   if(reply->error()||obj.contains("error")){notice="请求失败，请检查服务或密钥";return;}
   QString zh=obj["subtitle"].toString(),ja=obj["sentence"].toString(),mood=obj["emotion"].toString();
   if(zh.isEmpty()||zh==greeting||blocked()){notice="本次未展示";return;}
   auto finish=[this,zh,mood,gen](QUrl url){
    if(gen!=generation||blocked())return;
    if(quiet)url=QUrl();
    greeting=zh;unanswered=true;first=false;notice="已展示";
    present(zh,mood,url);
   };
   if(quiet||!on("voice")||ja.isEmpty()){finish({});return;}
   QUrl u("http://127.0.0.1:9880/speak");QUrlQuery q;q.addQueryItem("text",ja);q.addQueryItem("text_lang","ja");u.setQuery(q);
   QNetworkRequest request(u);request.setTransferTimeout(12000);auto t=net.get(request);pending=t;
   connect(t,&QNetworkReply::finished,this,[this,t,gen,finish]{
    t->deleteLater();if(gen!=generation)return;pending=nullptr;
    auto path=QJsonDocument::fromJson(t->readAll()).object()["url"].toString();
    finish(path.startsWith("/audio/")?QUrl("http://127.0.0.1:9880"+path):QUrl());
   });
  });
 }
 QString preview(){
  QStringList lines;
  if(on("apps")&&knownGroup(sampledExe).isEmpty())lines<<"未分类，暂停主动搭话和语音";
  if(on("apps")&&on("autoClassify"))lines<<"自动分类　"+lookupStatus;
  if(on("media"))lines<<"媒体状态　"+mediaState;
  if(on("apps")&&on("media")){
   auto status=videoSummary();
   lines<<"视频判断　"+(status.isEmpty()?QString("未匹配到前台视频"):status+"，暂停主动搭话");
  }
  if(on("dnd"))lines<<QString("免打扰　")+(quiet?"生效中":"待命");
  if(on("talk"))lines<<QString("今日请求 %1 / %2　近一小时 %3　冷却 %4 分钟\n%5").arg(daily()).arg(num("dayMax",8)).arg(hourly()).arg(qMax<qint64>(0,stamp("last")+cooldown()-now()+59)/60).arg(notice);
  return "聊天时附带的临时信息\n\n"+(context().isEmpty()?QString("无"):context())+"\n\n"+lines.join("\n");
 }
 void panel();
};

inline void Companions::panel(){
 QDialog d(QApplication::activeModalWidget()?QApplication::activeModalWidget():host);
 d.setWindowTitle("露娜 · 插件管理   4.2");d.resize(695,525);
 d.setStyleSheet("QDialog{background:#f4f6fb;color:#202842} QListWidget,QPlainTextEdit,QLineEdit,QSpinBox,QComboBox{background:white;color:#233453;border:1px solid #dae1ec;border-radius:5px;padding:5px} QListWidget::item{padding:10px 6px} QListWidget::item:selected{background:#e3eaff;color:#2449a4} QLabel,QCheckBox{color:#243553} QPushButton{padding:6px 12px;border-radius:6px;background:#e2e9f9;color:#204180} QPushButton:hover{background:#ccdaf9} QScrollArea{border:0;background:transparent}");
 auto all=new QVBoxLayout(&d);all->setContentsMargins(20,18,20,16);
 auto top=new QLabel("陪伴插件     /     更改即时生效 · 关闭后停止对应任务");all->addWidget(top);
 auto row=new QHBoxLayout;all->addLayout(row,1);
 auto list=new QListWidget;list->setFixedWidth(165);row->addWidget(list);
 auto pages=new QStackedWidget;row->addWidget(pages,1);
 QStringList desc={
 "只识别前台程序。短暂切换保留主要活动。聊天时附带活动分类和时长。自动分类可单独开启。",
 "与应用感知同时开启可识别前台 B 站网页。独立读取前台标题，可能包含文件名、网页或聊天内容。聊天时会发送至 DeepSeek，请谨慎开启。",
 "优先读取 Windows 系统媒体会话。网易云、B站客户端和常用浏览器未接入时检测音频输出。浏览器音频无法定位标签页，静音段可能漏检。曲名和歌手需另行开启。",
 "只检查空闲时长，不读取按键内容。媒体插件报告播放时暂停空闲判断。返回问候还需开启主动对话。",
 "提供本地日期和时间，可附带星期与上次交谈间隔。不会联网查询日历。",
 "游戏策略需要应用感知。默认在游戏首次进入前台时用本地文字问候一次，遵守免打扰和近期对话冷却。通过本地筛选后才请求 DeepSeek，可能产生费用。模型可保持沉默。失败和沉默也计入上限，同类请求间隔至少两小时。",
 "仅影响主动互动。指定程序匹配前台进程，独立于应用感知。自动隐藏后，可从托盘恢复。"};
 for(int i=0;i<7;i++){
  QString key=keys[i];
  list->addItem((on(key)?"●  ":"○  ")+names[i]);
  auto area=new QScrollArea;area->setWidgetResizable(true);pages->addWidget(area);
  auto box=new QWidget;area->setWidget(box);auto form=new QFormLayout(box);
  form->setVerticalSpacing(12);form->setContentsMargins(15,14,15,14);
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  auto enable=new QCheckBox("启用"+names[i]);enable->setStyleSheet("font-size:16px;font-weight:600");enable->setChecked(on(key));form->addRow(enable);
  auto label=new QLabel(desc[i]);label->setWordWrap(true);form->addRow(label);
  auto change=[this,key,list,i](QString k,QVariant v){
   s.setValue(k,v);
   if(key=="apps")activity={};
   if(k=="elapsed"&&!v.toBool())s.remove("lastChat");
   if(key=="media")stopMedia();
   if(key=="title"){title.clear();if(activity.active=="B站网页"||activity.candidate=="B站网页")activity={};}
   list->item(i)->setText((on(key)?"●  ":"○  ")+names[i]);reload();
  };
  connect(enable,&QCheckBox::toggled,&d,[=](bool b){change(key,b);});
  auto check=[&](QString k,QString name,bool def=false){
   auto w=new QCheckBox(name);w->setChecked(on(k,def));form->addRow(w);
   connect(w,&QCheckBox::toggled,&d,[=](bool b){change(k,b);});
  };
  auto spin=[&](QString k,QString name,int def,int lo,int hi){
   auto w=new QSpinBox;w->setRange(lo,hi);w->setValue(num(k,def));form->addRow(name,w);
   connect(w,&QSpinBox::valueChanged,&d,[=](int b){change(k,b);});
  };
  auto line=[&](QString k,QString name,QString hint){
   auto w=new QLineEdit(str(k));w->setPlaceholderText(hint);form->addRow(name,w);
   connect(w,&QLineEdit::editingFinished,&d,[=]{if(w->text()!=str(k))change(k,w->text());});
  };
  if(i==0){
   check("activityHistory","在本机记录应用历史（程序名、分类和时长，不含标题）");
   check("autoClassify","用 DeepSeek 自动分类陌生应用");
   auto scanApps=new QPushButton("扫描已安装应用并批量分类");
   form->addRow(scanApps);
   connect(scanApps,&QPushButton::clicked,&d,[this]{
    if(batching){stopLookup();lookupStatus="已停止，已添加的分类已保存";}
    else startBatch();
   });
   auto state=new QLabel;
   state->setWordWrap(true);
   form->addRow(state);
   auto updateState=[this,state,scanApps]{
    scanApps->setEnabled(on("apps")&&on("autoClassify"));
    scanApps->setText(batching?"停止批量分类":"扫描已安装应用并批量分类");
    if(!on("apps"))state->setText("启用应用感知后开始识别");
    else if(!on("autoClassify"))state->setText("自动分类已关闭");
    else state->setText(QString("已添加 %1 个程序 · 今日查询 %2 / 30　%3")
      .arg(ruleKeys(str("rules")).size()).arg(str("lookupDate")==today()?num("lookupCount"):0)
      .arg(lookupStatus.isEmpty()?QString("等待新的前台应用"):lookupStatus));
   };
   auto stateTimer=new QTimer(state);
   connect(stateTimer,&QTimer::timeout,state,updateState);
   stateTimer->start(1000);
   updateState();
   auto hint=new QLabel("扫描安装记录和开始菜单，优先在本机匹配。陌生应用仅发送 exe 文件名给 DeepSeek，每批最多 12 个，每日最多查询 30 次，使用 DeepSeek 额度。确定的结果直接添加到「自定义分类」，可编辑或删除。删除后跳过该程序。未分类时暂停主动搭话和语音。");
   hint->setWordWrap(true);
   form->addRow(hint);
   auto retry=new QPushButton("允许重新识别已删除和未确定的程序");
   form->addRow(retry);
   connect(retry,&QPushButton::clicked,&d,[this]{
    s.remove("skippedApps");
    retryAfter.clear();
    importKnownWindows();
    reload();
   });
   spin("interval","采样间隔（秒）",5,2,60);spin("delay","活动确认（秒）",60,5,600);
   line("exclude","忽略程序","qq.exe, weixin.exe");
   auto rules=new QPlainTextEdit(str("rules"));rules->setPlaceholderText("每行一条，例如\ncode.exe=写代码\nmygame.exe=游戏");
   auto program=new QLineEdit;
   program->setPlaceholderText("输入程序名或选择 exe 文件");
   auto browse=new QPushButton("浏览…");
   auto programRow=new QHBoxLayout;
   programRow->addWidget(program,1);
   programRow->addWidget(browse);
   form->addRow("应用程序",programRow);
   connect(browse,&QPushButton::clicked,&d,[program]{
    auto file=QFileDialog::getOpenFileName(program,"选择应用程序",{},"应用程序 (*.exe)");
    if(!file.isEmpty())program->setText(QFileInfo(file).fileName());
   });
   auto group=new QComboBox;
   group->setEditable(true);
   group->setInsertPolicy(QComboBox::NoInsert);
   group->lineEdit()->setMaxLength(32);
   group->lineEdit()->setPlaceholderText("选择分类或输入新名称");
   auto add=new QPushButton("添加分类");
   auto categoryRow=new QHBoxLayout;
   categoryRow->addWidget(group,1);
   categoryRow->addWidget(add);
   form->addRow("应用分类",categoryRow);
   auto refreshGroups=[group,rules]{
    auto selected=group->currentText();
    QStringList names={"编程","学习","绘画设计","音视频制作","会议","开发工具","游戏","文档办公","阅读","浏览器","AI 对话","视频","音乐应用","社交","B站客户端"};
    for(auto rule:rules->toPlainText().split('\n')){
     auto name=rule.section('=',1,1).trimmed();
     if(!name.isEmpty()&&!names.contains(name))names<<name;
    }
    group->clear();
    group->addItems(names);
    group->setEditText(selected);
   };
   refreshGroups();
   connect(rules,&QPlainTextEdit::textChanged,&d,refreshGroups);
   connect(add,&QPushButton::clicked,&d,[program,group,rules]{
    auto exe=QFileInfo(program->text().trimmed().remove('"')).fileName().trimmed();
    auto name=group->currentText().trimmed();
    auto suffix=QRegularExpression("[.]exe$",QRegularExpression::CaseInsensitiveOption);
    exe.remove(suffix);
    if(exe.isEmpty()||name.isEmpty()||exe.contains('=')||name.contains('=')){
     QMessageBox::information(program,"应用分类","请填写程序名和分类名，名称中不能包含等号。");
     return;
    }
    auto lines=rules->toPlainText().split('\n');
    for(int i=lines.size()-1;i>=0;--i){
     auto key=lines[i].section('=',0,0).trimmed().remove(suffix);
     if(lines[i].contains('=')&&key.compare(exe,Qt::CaseInsensitive)==0)lines.removeAt(i);
    }
    while(!lines.isEmpty()&&lines.last().isEmpty())lines.removeLast();
    lines<<exe+".exe="+name;
    rules->setPlainText(lines.join('\n'));
    rules->moveCursor(QTextCursor::End);
    program->clear();
   });
   ruleEditor=rules;
   rules->setMinimumHeight(105);
   form->insertRow(5,"自定义分类",rules);
   connect(rules,&QPlainTextEdit::textChanged,&d,[=]{
    auto text=rules->toPlainText();
    if(text==str("rules"))return;
    recordDeletions(text);
    change("rules",text);
   });
  }
  if(i==1)line("titleExclude","忽略标题","msedge.exe, chrome.exe");
  if(i==2){check("details","允许读取并发送曲名、歌手或视频标题");spin("poll","采样间隔（秒）",10,5,60);line("mediaExclude","忽略媒体来源","来源名称，逗号分隔");}
  if(i==3){spin("awayMin","离开判定（分钟）",5,1,180);spin("chance","问候概率（%）",45,0,100);check("locks","识别锁屏",true);check("controller","识别手柄操作",true);check("cross","允许跨天问候",true);}
  if(i==4){check("weekday","显示星期",true);check("elapsed","记录上次聊天时间并计算间隔",true);}
  if(i==5){
   auto games=new QComboBox;
   games->addItems({"仅开始时搭话一次","全程安静","按普通频率搭话"});
   games->setCurrentIndex(gameMode());
   form->addRow("游戏时",games);
   connect(games,&QComboBox::currentIndexChanged,&d,[=](int mode){change("gameMode",mode);});
   spin("freq","普通事件触发率（%）",20,1,100);spin("cool","最短间隔（分钟）",30,1,240);
   spin("hourMax","每小时上限",2,1,10);spin("dayMax","每日上限",8,1,40);
   check("slow","未回复时延长冷却",true);check("voice","主动搭话播放语音");check("recall","允许结合近期对话和长期记忆");
  }
  if(i==6){
   auto mode=new QComboBox;mode->addItems({"仅静音","暂停主动对话","暂停并隐藏露娜"});mode->setCurrentIndex(num("policy",1));form->addRow("免打扰方式",mode);
   connect(mode,&QComboBox::currentIndexChanged,&d,[=](int v){change("policy",v);});
   check("full","全屏时启用",true);
   line("silent","指定程序","zoom.exe, teams.exe, wemeetapp.exe");
   check("schedule","定时启用（起止相同为全天）");spin("from","开始小时",23,0,23);spin("to","结束小时",8,0,23);
   auto temp=new QPushButton("临时免打扰 60 分钟");auto end=new QPushButton("取消临时免打扰");form->addRow(temp,end);
   connect(temp,&QPushButton::clicked,&d,[=]{change("pause",now()+3600);});
   connect(end,&QPushButton::clicked,&d,[=]{change("pause",0);});
  }
 }
 list->addItem("环境感知预览");auto view=new QPlainTextEdit;view->setReadOnly(true);pages->addWidget(view);
 QTimer refresh;auto update=[&]{if(list->currentRow()==7)view->setPlainText(preview());};
 connect(&refresh,&QTimer::timeout,&d,update);refresh.start(1000);
 connect(list,&QListWidget::currentRowChanged,&d,[&](int i){pages->setCurrentIndex(i);update();});list->setCurrentRow(0);
 auto foot=new QHBoxLayout;all->addLayout(foot);auto reset=new QPushButton("恢复默认设置");foot->addWidget(reset);foot->addStretch();
 auto done=new QPushButton("完成");foot->addWidget(done);
 connect(done,&QPushButton::clicked,&d,&QDialog::accept);
 connect(reset,&QPushButton::clicked,&d,[&]{
  if(QMessageBox::question(&d,"恢复默认设置","关闭全部陪伴插件并恢复参数？原有聊天和记忆不受影响。")==QMessageBox::Yes){
   for(auto k:s.childKeys())if(!QStringList{"count","last","date","hours","lookupDate","lookupCount"}.contains(k))s.remove(k);
   reload();d.accept();
  }
 });
 d.exec();s.sync();
}


