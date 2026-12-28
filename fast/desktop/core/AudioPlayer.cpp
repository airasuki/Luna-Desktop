#include <QNetworkReply>
#include <QNetworkProxy>
/*

AudioPlayer

Wrap QMediaPlayer + QAudioOutput.

API:

void play(const QUrl& urlOrPath);

void stop();

bool isPlaying() const;

Signals:

started(); finished(); error(QString)

Hook mediaStatusChanged / playbackStateChanged to detect end, then emit finished().

*/
#include "AudioPlayer.h"
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QSettings>
#include <QSlider>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include <QtEndian>
#include <QFile>
#include <cmath>

// Luna's soundfile WAV output is mono PCM16. Leave other encodings untouched.
static QByteArray lunaGain(QByteArray wav,int percent){
  if(percent<=100||wav.size()<44||!wav.startsWith("RIFF")||wav.mid(8,4)!="WAVE")return wav;
  int rate=0;
  for(qsizetype pos=12;pos+8<=wav.size();){
    auto name=wav.mid(pos,4);
    qsizetype len=qFromLittleEndian<quint32>(wav.constData()+pos+4);
    pos+=8;
    if(len>wav.size()-pos)return wav;
    if(name=="fmt "&&len>=16){
      const char *f=wav.constData()+pos;
      if(qFromLittleEndian<quint16>(f)!=1||qFromLittleEndian<quint16>(f+2)!=1||
         qFromLittleEndian<quint16>(f+14)!=16)return wav;
      rate=qFromLittleEndian<quint32>(f+4);
    }
    if(name=="data"&&rate>=8000&&rate<=192000&&len%2==0){
      auto *raw=wav.data()+pos;
      auto sample=[raw](qsizetype i){return int(qFromLittleEndian<qint16>(raw+2*i));};
      const float target=qBound(100,percent,300)*.01f;
      const float attack=(target-1)/(.006f*rate),release=(target-1)/(.10f*rate);
      QVector<float> gain(len/2);
      float g=target;
      // Walk backwards for lookahead, then limit the recovery rate forwards.
      for(qsizetype i=gain.size();i-->0;){
        g=qMin(target,qMin(g+attack,32000.f/qMax(1,std::abs(sample(i)))));
        gain[i]=g;
      }
      g=target;
      for(qsizetype i=0;i<gain.size();++i){
        g=qMin(g+release,gain[i]);
        qToLittleEndian<qint16>(qRound(sample(i)*g),raw+2*i);
      }
      break;
    }
    pos+=len+(len&1);
  }
  return wav;
}

AudioPlayer::AudioPlayer(QObject* parent) : QObject(parent) {
  player_ = new QMediaPlayer(this);
  audio_  = new QAudioOutput(this);
  player_->setAudioOutput(audio_);
  setVolume(QSettings().value("voiceVolume",80).toInt());
  downloads_.setProxy(QNetworkProxy::NoProxy);
  hookSignals();
}

void AudioPlayer::hookSignals() {
  // End-of-media
  connect(player_, &QMediaPlayer::mediaStatusChanged, this,
          [this](QMediaPlayer::MediaStatus st){
            if (st == QMediaPlayer::EndOfMedia) emit finished();
          });

  // Qt 6: errorChanged() has NO args; query player_->error()
  connect(player_, &QMediaPlayer::errorChanged, this, [this](){
    if (player_->error() != QMediaPlayer::NoError) {
      const QString msg = player_->errorString().isEmpty()
                        ? QStringLiteral("Audio error")
                        : player_->errorString();
      emit error(msg);
    }
  });
}

void AudioPlayer::play(const QUrl& url) {
  stop();
  if(url.isLocalFile()){
    QFile f(url.toLocalFile());
    if(level_>100&&f.size()<=32000000&&f.open(QIODevice::ReadOnly)){
      auto data=f.readAll();
      if(data.startsWith("RIFF")&&data.mid(8,4)=="WAVE"){playWav(data);return;}
    }
    player_->setSource(url); player_->play(); return;}
  QNetworkRequest request(url);
  request.setTransferTimeout(110000);
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
  auto *reply=downloads_.get(request);
  const auto id=generation_;
  connect(reply,&QNetworkReply::finished,this,[this,reply,id]{
    reply->deleteLater();
    if(id!=generation_)return;
    const auto bytes=reply->readAll();
    if(reply->error()!=QNetworkReply::NoError || !bytes.startsWith("RIFF") || bytes.mid(8,4)!="WAVE" || bytes.size()<=44){
      emit error(QStringLiteral("语音获取失败"));
      return;
    }
    playWav(bytes);
  });
}

void AudioPlayer::playWav(const QByteArray &bytes){
    applied_=qMax(100,level_);
    setVolume(level_);
    wav_.setData(lunaGain(bytes,level_));
    wav_.open(QIODevice::ReadOnly);
    player_->setSourceDevice(&wav_,QUrl("file:///luna.wav"));
    player_->play();
}

void AudioPlayer::stop() {
  ++generation_;
  player_->stop();
  player_->setSource(QUrl());
  wav_.close();
  applied_=100;setVolume(level_);
}

bool AudioPlayer::isPlaying() const {
  return player_->playbackState() == QMediaPlayer::PlayingState;
}

void AudioPlayer::setVolume(int percent) {
  level_=qBound(0,percent,300);
  const qreal v=qMin(1.0,double(level_)/applied_);
  audio_->setVolume(v);
}

QWidget *AudioPlayer::volumeControl() {
  auto *row=new QWidget;
  auto *layout=new QHBoxLayout(row);
  layout->setContentsMargins(0,0,0,0);
  auto *level=new QSlider(Qt::Horizontal);
  level->setRange(0,300);
  level->setToolTip("超过 100% 时，从下一句开始增强声音，并限制峰值。");
  level->setPageStep(5);
  level->setAccessibleName("露娜音量");
  auto *label=new QLabel;
  label->setMinimumWidth(54);
  auto *mute=new QPushButton;
  auto *reset=new QPushButton("默认");
  layout->addWidget(level,1);
  layout->addWidget(label);
  layout->addWidget(mute);
  layout->addWidget(reset);
  auto display=[label,mute](int n){
    label->setText(QString::number(n)+" %");
    mute->setText(n?"静音":"恢复");
  };
  level->setValue(level_);
  display(level->value());
  connect(level,&QSlider::valueChanged,this,[this,display](int n){
    setVolume(n);
    QSettings settings;
    settings.setValue("voiceVolume",n);
    if(n)settings.setValue("voicePrevious",n);
    display(n);
  });
  connect(mute,&QPushButton::clicked,level,[level]{
    level->setValue(level->value()?0:qBound(1,QSettings().value("voicePrevious",80).toInt(),300));
  });
  connect(reset,&QPushButton::clicked,level,[level]{level->setValue(80);});
  return row;
}
