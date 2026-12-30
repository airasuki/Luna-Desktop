#include <QTextEdit>
#include <QScrollBar>
#include <QProcess>
#include <QFileIconProvider>
#include <QMenu>
#include <QApplication>
#include <QFile>
#include <QDir>
#include <QTextStream>
#include "../ui/MainWindow.h"
#include "../ui/MemoryDialog.h"
#include <QLockFile>
#include <QTimer>
#include <QTemporaryDir>
#include "../ui/ApiDialog.h"
#include "../ui/RelationshipDialog.h"
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QAudioOutput>
#include "../core/BackendClient.h"
#include "../core/AudioPlayer.h"
#include "../core/ModeManager.h"
#include "../ui/IOOverlay.h"

static void loadQss(QApplication& app) {
  // try a few common locations: beside the exe (copied by CMake), or source tree
  const QStringList candidates = {
    QCoreApplication::applicationDirPath() + "/app/style.qss",
    QDir::currentPath() + "/app/style.qss"
  };
  
  for (const auto& path : candidates) {
    QFile f(path);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
      const QString qss = QString::fromUtf8(f.readAll());
      app.setStyleSheet(qss);
      return;
    }
  }
  // no stylesheet found → fine; app still runs
}

#include "../ui/Test39.h"
int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  if(app.arguments().contains("--check-volume")){
    QTemporaryDir tmp;
    if(!tmp.isValid())return 80;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    app.setOrganizationName("VolumeTest");app.setApplicationName("Test");
    AudioPlayer sound;
    QScopedPointer<QWidget> row(sound.volumeControl());
    auto *slider=row->findChild<QSlider*>();
    auto buttons=row->findChildren<QPushButton*>();
    auto volume=[](AudioPlayer &s){return qRound(100*s.findChild<QAudioOutput*>()->volume());};
    if(!slider||buttons.size()!=2||volume(sound)!=80)return 81;
    slider->setValue(31);
    if(volume(sound)!=31)return 82;
    buttons.first()->click();
    if(volume(sound)!=0)return 83;
    buttons.first()->click();
    AudioPlayer reopened;
    if(volume(sound)!=31||volume(reopened)!=31)return 84;
    slider->setValue(100);
    if(volume(sound)!=100)return 85;
    slider->setValue(200);
    buttons.first()->click();buttons.first()->click();
    AudioPlayer boosted;
    QScopedPointer<QWidget> boostedRow(boosted.volumeControl());
    if(boostedRow->findChild<QSlider*>()->value()!=200)return 87;
    QByteArray sample=QByteArray::fromHex("524946462c00000057415645666d74201000000001000100007d000000fa0000020010006461746108000000e80318fcff7f0080");
    if(lunaGain(sample,100)!=sample||lunaGain(sample.left(46),300)!=sample.left(46))return 88;
    auto out=lunaGain(sample,300);
    if(out.mid(48).toHex()!="007d0083")return 89;
    sample.replace(48,4,QByteArray(4,0));
    if(lunaGain(sample,200).mid(44,4).toHex()!="d00730f8")return 90;
    buttons.last()->click();
    return volume(sound)==80?0:86;
  }
  if(app.arguments().contains("--check-planner")){
    QTemporaryDir tmp;
    if(!tmp.isValid())return 70;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    app.setOrganizationName("PlannerTest");app.setApplicationName("Test");
    QWidget host;Companions c(&host);
    int shown=0;
    c.busy=[](){return false;};
    c.present=[&](QString,QString,QUrl){++shown;};
    LunaPlanner p(&c);
    p.openPanel();p.natural->setChecked(false);
    p.start->click();p.dispatch();
    if(shown!=1||!p.deadline)return 71;
    if(!p.subjects->isEditable()||!p.topic->isEnabled()||p.topic->isReadOnly())return 91;
    const auto originalEnd=p.deadline;
    p.topic->setText("数学分析");p.topic->editingFinished();
    if(p.activeTopic!="数学分析"||p.deadline!=originalEnd||!p.settings.value("recentTopics").toStringList().contains("数学分析"))return 92;
    p.start->click();if(!p.remaining||p.deadline)return 72;
    p.start->click();
    auto n=p.now();
    p.segmentStart=n-60;p.deadline=n;p.advance(n);
    if(!p.resting||p.timerCue!="专注结束")return 73;
    p.advance(p.deadline);
    if(p.resting||p.timerCue!="休息结束")return 74;
    p.reset->click();
    auto t=QDateTime::fromSecsSinceEpoch(n);
    p.items.append({"1","测试",t.addSecs(120),0,true});
    if(p.due(n).stage!=1||p.due(n+120).stage!=2||p.due(n+721).stage!=3)return 75;
    p.items[0].when=t;p.items[0].done=true;
    if(p.due(n).reason!="今日完成")return 76;
    p.items.append({"2","测试",t.addDays(-2),1,false});
    p.nextSpeech=0;p.dispatch();
    if(p.items[1].when<=t||shown!=2)return 77;
    p.save();LunaPlanner restored(&c);
    if(restored.items.size()!=2||restored.stats.value(t.date()).first!=1)return 78;
    if(app.arguments().contains("--check-dialogue")){
        p.natural->setChecked(true);p.speak->setChecked(false);
        p.topic->setText("数学分析");p.start->click();p.nextSpeech=0;p.dispatch();
        QElapsedTimer wait;wait.start();
        while(shown<3&&wait.elapsed()<8000){app.processEvents();QThread::msleep(10);}
        if(shown!=3||c.greeting!="测试回应")return 79;
    }
    return 0;
  }

  if(app.arguments().contains("--installed-programs")){
    auto apps=Companions::installedPrograms();
    auto bytes=QJsonDocument(QJsonArray::fromStringList(apps)).toJson(QJsonDocument::Compact);
    DWORD written=0;
    bool ok=WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),bytes.constData(),DWORD(bytes.size()),&written,nullptr);
    return ok&&written==DWORD(bytes.size())?0:1;
  }
  if(app.arguments().contains("--check-plugins")){
    Luna39::Activity a;
    a.see("code",100,60);a.see("code",160,60);
    a.see("browser",200,60);a.see("browser",260,60);
    if(a.recent(1099)!="code"||!a.recent(1100).isEmpty())return 93;
    return test39();
  }
  QApplication::setApplicationName("luna-sama");
  QApplication::setOrganizationName("nana14");
  if(app.arguments().contains("--check-key")){
    QTemporaryDir test;
    if(!test.isValid())return 19;
    const QByteArray example("demo_value_for_dpapi_test");
    QString file=test.filePath("sample");
    if(!LunaKey::store(example,file))return 20;
    QFile key(file);
    if(!key.open(QIODevice::ReadOnly))return 21;
    QByteArray encrypted=key.readAll();
    DATA_BLOB src{DWORD(encrypted.size()),reinterpret_cast<BYTE*>(encrypted.data())},plain{};
    if(encrypted.contains(example)||!CryptUnprotectData(&src,nullptr,nullptr,nullptr,nullptr,1,&plain))return 22;
    bool ok=QByteArray(reinterpret_cast<char*>(plain.pbData),plain.cbData)==example;
    LocalFree(plain.pbData);
    return ok?0:23;
  }
  if (app.arguments().contains("--check-relationship")) {
    RelationshipDialog panel(nullptr);
    panel.setAttribute(Qt::WA_DontShowOnScreen);
    panel.show();
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&app,[&]{
      if(!panel.isEnabled())return;
      auto *score=panel.findChild<QSpinBox*>();
      auto *bar=panel.findChild<QProgressBar*>();
      if(!score || !bar || panel.findChildren<QCheckBox*>().size()!=3 || !panel.findChild<QComboBox*>("datingMode")){app.exit(22);return;}
      for(auto *b:panel.findChildren<QPushButton*>())if(b->text()=="保存"&&!b->isEnabled()){app.exit(23);return;}
      score->setValue(85);
      for(auto *box:panel.findChildren<QCheckBox*>())if(box->text()=="隐藏具体分数")box->setChecked(true);
      app.exit(bar->value()==85 && score->isHidden() && bar->isHidden()?0:24);
    });
    poll.start(100);
    QTimer::singleShot(16000,&app,[&]{app.exit(25);});
    return app.exec();
  }
  if (app.arguments().contains("--check-panel")) {
    MemoryDialog panel(nullptr);
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
      if(!panel.isEnabled())return;
      auto *slider=panel.findChild<QSlider*>();
      auto fields=panel.findChildren<QComboBox*>();
      bool loaded=false,versions=false;
      for(auto *box:fields)if(box->findText("V1.0")>=0 && box->findText("V1.1")>=0 && box->findText("V1.2")>=0 && box->findText("V1.3")>=0 && box->findText("V1.4")>=0 && box->currentText()=="V"+QSettings().value("prompt_version_38","1.3").toString())versions=true;
      for(auto *box:fields)if(box->findText("生日")>=0)loaded=true;
      auto *recent=panel.findChild<QSpinBox*>("recentTurns");
      auto *semantic=panel.findChild<QCheckBox*>("semanticNotes");
      app.exit(loaded && versions && slider && slider->maximum()==3 && panel.findChildren<QListWidget*>().size()==5 &&
               panel.tabs->count()==7 && recent && recent->maximum()==20 && semantic && semantic->isEnabled()?0:17);
    });
    timer.start(100);
    QTimer::singleShot(10000,&app,[&]{app.exit(18);});
    return app.exec();
  }
  if(app.arguments().contains("--check-caption")){
    QWidget host;
    host.setAttribute(Qt::WA_DontShowOnScreen);
    host.resize(360,440);
    IOOverlay box(&host);
    host.show();
    QRect original(100,330,160,90);
    box.setBounds(original);
    auto *body=box.findChild<QTextEdit*>("dialogueText");
    if(!body)return 40;
    const auto sample=QStringLiteral("今天就先休息吧，朝日。明天再来找我。");
    box.showOutput(sample.repeated(3));
    app.processEvents();
    if(body->toPlainText()!=sample.repeated(3)||body->verticalScrollBar()->maximum()>0)return 41;
    box.showOutput(sample.repeated(30));
    app.processEvents();
    if(body->toPlainText()!=sample.repeated(30)||body->verticalScrollBar()->maximum()<=0)return 42;
    body->verticalScrollBar()->setValue(body->verticalScrollBar()->maximum());
    if(body->verticalScrollBar()->value()==0)return 43;
    box.backToInputMode();
    return box.geometry()==original ? 0:44;
  }
  if (app.arguments().contains("--smoke")) {
    MainWindow test;
    auto* backend=test.findChild<BackendClient*>();
    auto* media=test.findChild<QMediaPlayer*>();
    auto* overlay=test.findChild<IOOverlay*>();
    auto* modes=test.findChild<ModeManager*>();
    if (!backend || !media || !overlay || !modes || modes->currentImage().isNull()) return 10;
    media->audioOutput()->setMuted(true);
    QFile log(QDir::currentPath()+"/smoke.txt");
    if (!log.open(QIODevice::WriteOnly|QIODevice::Truncate)) return 11;
    QTextStream out(&log);
    QElapsedTimer clock;clock.start();
    int updates=0,ends=0,voices=0;
    QObject::connect(backend,&BackendClient::status,&app,[&](const QString& msg){
      if(msg.startsWith("「")) {
        if (!updates++) out<<"first_text_ms "<<clock.elapsed()<<Qt::endl;
      }
    });
    QObject::connect(backend,&BackendClient::ready,&app,[&](const BackendResult& result){
      out<<"subtitle "<<result.echoText<<Qt::endl;
      if(result.echoText.isEmpty() || result.echoText.startsWith("「")) {app.exit(16);return;}
      ++ends;out<<"ready_ms "<<clock.elapsed()<<" updates "<<updates<<Qt::endl;
    });
    QObject::connect(backend,&BackendClient::error,&app,[&](const QString& e){out<<e<<Qt::endl;app.exit(12);});
    QObject::connect(media,&QMediaPlayer::errorOccurred,&app,[&](auto,QString msg){out<<msg<<Qt::endl;app.exit(13);});
    QObject::connect(media,&QMediaPlayer::mediaStatusChanged,&app,[&](auto state){
      if(state==QMediaPlayer::EndOfMedia){
        out<<"finished_ms "<<clock.elapsed()<<" ready "<<ends<<" voices "<<voices<<Qt::endl;
        app.exit(ends==1 && voices==1 && updates>0 ? 0:14);
      }
    });
    QObject::connect(media,&QMediaPlayer::positionChanged,&app,[&](qint64 position){
      if(position>0 && !voices){voices++;out<<"audio_progress_ms "<<clock.elapsed()<<Qt::endl;}
    });
    QTimer::singleShot(0,&app,[&]{emit overlay->submitted(app.arguments().contains("--check-session")
      ? QStringLiteral("你还记得我的生日吗？") : QStringLiteral("露娜，今天的天气真好啊。"));});
    QTimer::singleShot(150000,&app,[&]{app.exit(15);});
    return app.exec();
  }

  // Lock file in temp dir, unique name for your app
    QLockFile lockFile(QDir::temp().absoluteFilePath("luna_sama.lock"));
    lockFile.setStaleLockTime(0);  // never auto-release
    if (!lockFile.tryLock()) {
        // Already running
        qWarning("Another instance is already running.");
        return 0;
    }

  MainWindow w;
  QMenu trayMenu;
  QSystemTrayIcon tray(QFileIconProvider().icon(QFileInfo(app.applicationFilePath())),&w);
  auto restore=[&]{w.showNormal(); w.raise(); w.activateWindow();};
  trayMenu.addAction("显示露娜",restore);
  trayMenu.addAction("隐藏露娜",&w,&QWidget::hide);
  trayMenu.addAction("番茄钟与日程…",&w,[&]{w.planner->openPanel();});
  trayMenu.addSeparator();
  trayMenu.addAction("退出露娜",[]{qApp->quit();});
  tray.setContextMenu(&trayMenu);
  tray.setToolTip("露娜 · 单击显示，右键退出");
  QObject::connect(&tray,&QSystemTrayIcon::activated,&w,[&](auto reason){
    if(reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick)restore();
  });
  if(QSystemTrayIcon::isSystemTrayAvailable() && !tray.icon().isNull())tray.show();
  const bool check=app.arguments().contains("--check-lifecycle");
  if(check)w.setAttribute(Qt::WA_DontShowOnScreen);
  w.show();
  if(!check && !QFileInfo::exists(LunaKey::path()))QTimer::singleShot(0,&w,[&]{LunaKey::edit(&w);});
  if(check)QTimer::singleShot(0,&app,[&]{
    if(!tray.isVisible()){app.exit(31);return;}
    trayMenu.actions().at(1)->trigger();
    if(w.isVisible()){app.exit(32);return;}
    trayMenu.actions().first()->trigger();
    if(!w.isVisible()){app.exit(33);return;}
    trayMenu.actions().last()->trigger();
  });
  const int status=app.exec();
  tray.hide();
  w.hide();
  QProcess stop;
  const auto script=QDir::cleanPath(app.applicationDirPath()+"/../../stop-services.ps1");
  stop.start(qEnvironmentVariable("SystemRoot")+"/System32/WindowsPowerShell/v1.0/powershell.exe",
             {"-NoProfile","-NonInteractive","-ExecutionPolicy","RemoteSigned","-WindowStyle","Hidden","-File",QDir::toNativeSeparators(script)});
  if(!stop.waitForFinished(15000) || stop.exitCode()!=0)return 34;
  return status;
}

