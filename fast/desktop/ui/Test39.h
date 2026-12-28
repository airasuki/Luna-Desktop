#pragma once
static int checkVideoSources(){
 using namespace Luna39;
 const QString page="数学分析 第十讲_哔哩哔哩_bilibili - Microsoft Edge";
 const QString edge="msedge.exe",client="哔哩哔哩.exe";
 Playback media;
 auto web=[&](QString title){return media.video(edge,"浏览器",title);};
 auto desktop=[&]{return media.video(client,"B站客户端",{});};
 media.add("cloudmusic.exe","数学分析 第十讲");
 if(web(page)!=VideoState::NoneDetected||desktop()!=VideoState::NoneDetected)return 51;
 media.add("BiliBiliPC","");
 if(desktop()!=VideoState::Player||web(page)!=VideoState::NoneDetected)return 52;
 media.add("chrome.exe","数学分析 第十讲");
 if(web(page)!=VideoState::NoneDetected)return 53;
 media.add("MSEdge","");
 if(web(page)!=VideoState::PossiblePage)return 54;
 for(auto title:QStringList{"","哔哩哔哩_bilibili - Edge","哔哩哔哩 (゜-゜)つロ 干杯~-bilibili - Edge","首页_哔哩哔哩","数学分析 - 搜索_哔哩哔哩","数学分析 - Edge"})
  if(web(title)!=VideoState::NoneDetected)return 55;
 media.add(edge,"其他标签页");
 if(web(page)!=VideoState::NoneDetected)return 56;
 media.add(edge,"数学分析 第十讲");
 if(web(page)!=VideoState::MatchedPage)return 57;
 media.sources.remove("bilibili");
 if(desktop()!=VideoState::NoneDetected)return 58;
 media.sources.remove("msedge");
 if(web(page)!=VideoState::NoneDetected)return 59;
 if(media.video("vlc.exe","视频","")!=VideoState::NoneDetected)return 60;
 media.add("vlc.exe","");
 if(media.video("vlc.exe","视频","")!=VideoState::Player)return 61;
 if(media.video("cloudmusic.exe","视频","")!=VideoState::NoneDetected)return 62;
 if(media.video("chrome.exe","浏览器","数学分析 第十讲_哔哩哔哩_bilibili")!=VideoState::MatchedPage)return 63;
 return 0;
}
static int test39(){
 if(int result=checkVideoSources())return result;
 using namespace Luna39;
 QTemporaryDir tmp;
 if(!tmp.isValid())return 10;
 QSettings::setDefaultFormat(QSettings::IniFormat);
 QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
 QApplication::setOrganizationName("LunaPluginTest");
 QWidget host;Companions c(&host);
 c.busy=[](){return true;};c.reload();
 if(c.tick.isActive()||!c.context().isEmpty()||c.media.state()!=QProcess::NotRunning)return 11;
 if(qApp->arguments().contains("--test-install-scan")){
  c.s.setValue("apps",true);
  c.s.setValue("autoClassify",true);
  c.s.setValue("rules","msedge.exe=手动分类");
  c.batchEndpoint=QUrl("http://127.0.0.1:18739/companion/classify-batch");
  c.startBatch();
  QElapsedTimer timer;
  timer.start();
  while(c.batching&&timer.elapsed()<45000){
   QCoreApplication::processEvents(QEventLoop::AllEvents,50);
   QThread::msleep(10);
  }
  if(c.batching||c.lookup||c.scanner||c.added<1||c.uncertain<1||c.num("lookupCount")<1)return 41;
  if(c.knownGroup("msedge.exe")!="手动分类")return 42;
  c.startBatch();
  c.stopLookup();
  if(c.batching||c.lookup||c.scanner)return 43;
  return 0;
 }
 if(qApp->arguments().contains("--measure")){
  auto sample=[](){
   QEventLoop loop;
   QTimer::singleShot(15000,&loop,&QEventLoop::quit);
   loop.exec();
  };
  sample();
  c.s.setValue("media",true);c.s.setValue("poll",5);c.reload();
  sample();
  c.s.clear();c.reload();
  sample();
  return c.tick.isActive()||c.media.state()!=QProcess::NotRunning?26:0;
 }
 if(category("YuanShen.exe","")!="游戏"||!category("launcher.exe","").isEmpty()||category("CoDe.exe","")!="编程"||category("game.exe","game.exe=自定义")!="自定义")return 12;
 Activity a;a.see("编程",0,60);if(!a.see("编程",60,60))return 13;
 for(int i=0;i<50;i++)a.see(i%2?"浏览器":"编程",70+5*i,60);
 if(a.active!="编程"||a.since!=0)return 14;
 if(!range(1,23,8)||range(14,23,8)||!range(16,12,17))return 15;
 if(allowed(9000,8500,0,1800,0,0,8,2)||allowed(9000,0,0,1800,8,0,8,2)||allowed(9000,0,0,1800,0,2,8,2)||allowed(9000,0,8800,1800,0,0,8,2)||!allowed(9000,0,0,1800,0,0,8,2))return 16;
 bool ok=false;
 QTimer::singleShot(10,&host,[&]{
  auto d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d){qApp->exit(17);return;}
  auto l=d->findChild<QListWidget*>();auto p=d->findChild<QStackedWidget*>();
  if(l&&p&&l->count()==8&&p->count()==8){
   ok=true;
   for(int i=0;i<7;i++){
    l->setCurrentRow(i);
    auto check=p->currentWidget()->findChild<QCheckBox*>();
    if(!check||check->isChecked()){ok=false;break;}
    if(i==0){
     auto page=p->currentWidget();
     if(!c.addClassification("msedge.exe",category("msedge.exe",{})))ok=false;
     if(!c.ruleEditor->toPlainText().contains("msedge.exe=浏览器")||c.addClassification("msedge.exe","游戏"))ok=false;
     if(qApp->arguments().contains("--live-classification")){
      c.s.setValue("apps",true);
      c.s.setValue("autoClassify",true);
      c.classify("blender.exe",c.now());
      QElapsedTimer timer;timer.start();
      while(c.lookup&&timer.elapsed()<20000)QCoreApplication::processEvents(QEventLoop::AllEvents,50);
      if(!c.ruleEditor->toPlainText().contains("blender.exe=")||c.num("lookupCount")!=1)ok=false;
      c.s.setValue("apps",false);
      c.s.setValue("autoClassify",false);
     }
     if(!c.addClassification("model.exe","绘画设计")||!c.ruleEditor->toPlainText().contains("model.exe=绘画设计"))ok=false;
     c.ruleEditor->clear();
     if(!c.s.value("skippedApps").toStringList().contains("model.exe"))ok=false;
     auto group=page->findChild<QComboBox*>();
     auto fields=page->findChildren<QLineEdit*>();
     auto buttons=page->findChildren<QPushButton*>();
     for(auto field:fields)if(field->placeholderText().contains("exe 文件"))field->setText("trial.exe");
     group->setEditText("数学分析复习");
     for(auto button:buttons)if(button->text()=="添加分类")button->click();
     if(category("TRIAL.exe",c.str("rules"))!="数学分析复习")ok=false;
    }
    check->click();if(!c.on(c.keys[i])||!c.tick.isActive())ok=false;
    check->click();if(c.on(c.keys[i])||c.tick.isActive())ok=false;
   }
   l->setCurrentRow(7);
  }
  d->accept();
 });
 c.panel();if(!ok)return 18;
 c.s.setValue("talk",true);c.s.setValue("away",true);c.s.setValue("chance",100);
 c.awayStart=c.now()-3600;c.back(c.now());
 if(c.reason!="用户返回"||!c.context().contains("刚返回"))return 19;
 c.s.setValue("talk",false);c.s.setValue("away",false);c.reload();
 if(c.tick.isActive()||!c.context().isEmpty()||c.media.state()!=QProcess::NotRunning)return 20;
 c.s.setValue("talk",true);
 c.s.setValue("apps",true);
 c.busy=[](){return false;};
 c.activity.candidate="游戏";
 if(!c.blocked())return 21;
 int openings=0;
 c.present=[&](QString,QString,QUrl){++openings;};
 c.gameStart(42,c.now());c.gameStart(42,c.now()+10000);
 if(openings!=1||c.daily())return 27;
 c.s.setValue("gameMode",Companions::Silent+0);
 c.gameStart(43,c.now()+10000);
 if(openings!=1||!c.blocked())return 28;
 c.s.setValue("gameMode",Companions::Normal+0);
 if(c.gaming())return 29;
 c.sampledExe="oddtool.exe";
 if(!c.unknownForeground("oddtool.exe"))return 31;
 c.s.setValue("classified",QVariantMap{{"oddtool.exe","学习"}});
 c.migrateClasses();
 if(c.knownGroup("oddtool.exe")!="学习"||c.s.contains("classified"))return 32;
 if(c.addClassification("ODDTOOL.exe","游戏"))return 36;
 c.s.setValue("autoClassify",true);
 if(c.unknownForeground("oddtool.exe")||!c.unknownForeground("other.exe"))return 33;
 c.s.setValue("rules","oddtool.exe=阅读");
 if(c.knownGroup("oddtool.exe")!="阅读")return 34;
 c.s.setValue("exclude","oddtool.exe");
 if(!c.unknownForeground("oddtool.exe"))return 35;
 c.s.setValue("autoClassify",false);
 c.s.remove("gameMode");
 if(category("哔哩哔哩.exe","")!="B站客户端"||!biliPage("测试_哔哩哔哩_bilibili - Edge")||biliPage("搜索哔哩哔哩"))return 30;
 c.lastScan=c.now();
 c.lastUser=c.now()-3600;c.lastCheck=0;c.reason.clear();c.step();
 if(c.pending||c.daily()!=0||!c.reason.isEmpty())return 26;
 c.lastUser=c.now();
 c.activity={};
 c.queue("用户返回");c.queue("活动变化");
 if(c.reason!="用户返回")return 22;
 c.s.setValue("clock",true);
 c.s.setValue("seen","2000-01-01");
 c.boot=c.now()-3600;c.lastCheck=c.now();c.reason.clear();c.step();
 if(c.first||!c.reason.isEmpty())return 23;
 c.s.setValue("poll",5);c.s.setValue("media",true);c.reload();
 QElapsedTimer elapsed;elapsed.start();
 while(c.waiting&&elapsed.elapsed()<7000)QCoreApplication::processEvents(QEventLoop::AllEvents,50);
 if(c.waiting||c.media.state()!=QProcess::Running||c.mediaState.isEmpty())return 24;
 if(qApp->arguments().contains("--check-media-stream")){
  auto mediaPid=c.media.processId();
  for(int i=0;i<3;i++){
   auto previous=c.lastMedia;
   QEventLoop loop;
   QTimer::singleShot(5700,&loop,&QEventLoop::quit);
   loop.exec();
   if(c.lastMedia<=previous||c.media.processId()!=mediaPid)return 64;
  }
 }
 c.sampledExe="哔哩哔哩.exe";
 c.playback.sources.clear();
 c.playback.add("cloudmusic.exe","音乐");
 if(c.videoState()!=VideoState::NoneDetected)return 65;
 c.playback.add("BiliBiliPC","");
 if(c.videoState()!=VideoState::Player)return 66;
 c.s.clear();c.reload();
 if(!c.playback.sources.isEmpty()||!c.incoming.sources.isEmpty())return 67;
 if(c.registered||c.tick.isActive()||c.waiting||!c.context().isEmpty()||c.media.state()!=QProcess::NotRunning)return 25;
 return 0;
}
