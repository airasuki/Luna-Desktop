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

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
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
      for(auto *box:fields)if(box->findText("V1.0")>=0 && box->findText("V1.1")>=0 && box->findText("V1.2")>=0)versions=true;
      for(auto *box:fields)if(box->findText("生日")>=0)loaded=true;
      auto *recent=panel.findChild<QSpinBox*>("recentTurns");
      auto *semantic=panel.findChild<QCheckBox*>("semanticNotes");
      app.exit(loaded && versions && slider && slider->maximum()==3 && panel.findChildren<QListWidget*>().size()==4 &&
               panel.tabs->count()==6 && recent && recent->maximum()==20 && semantic && semantic->isEnabled()?0:17);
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
