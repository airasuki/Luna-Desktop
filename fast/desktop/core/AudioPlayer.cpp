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

AudioPlayer::AudioPlayer(QObject* parent) : QObject(parent) {
  player_ = new QMediaPlayer(this);
  audio_  = new QAudioOutput(this);
  player_->setAudioOutput(audio_);
  audio_->setVolume(0.8);            // ~80%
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
  if(url.isLocalFile()){player_->setSource(url); player_->play(); return;}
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
    wav_.setData(bytes);
    wav_.open(QIODevice::ReadOnly);
    player_->setSourceDevice(&wav_,QUrl("file:///luna.wav"));
    player_->play();
  });
}

void AudioPlayer::stop() {
  ++generation_;
  player_->stop();
  player_->setSource(QUrl());
  wav_.close();
}

bool AudioPlayer::isPlaying() const {
  return player_->playbackState() == QMediaPlayer::PlayingState;
}

void AudioPlayer::setVolume(int percent) {
  const qreal v = qBound(0, percent, 100) / 100.0;
  audio_->setVolume(v);
}
