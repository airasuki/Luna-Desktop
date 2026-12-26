// AudioPlayer.h

/*
  Wraps QMediaPlayer/QAudioOutput
*/

#pragma once
#include <QObject>
#include <QUrl>
#include <QBuffer>
#include <QNetworkAccessManager>

class QMediaPlayer;
class QAudioOutput;

class AudioPlayer : public QObject {
  Q_OBJECT
public:
  explicit AudioPlayer(QObject* parent=nullptr);

  ~AudioPlayer() override { stop(); }
  void play(const QUrl& url);
  void stop();
  bool isPlaying() const;
  void setVolume(int percent);   // 0..100

signals:
  void finished();               // End of media reached
  void error(const QString& msg);

private:
  QMediaPlayer*  player_ = nullptr;
  QAudioOutput*  audio_  = nullptr;

  QNetworkAccessManager downloads_;
  QBuffer wav_;
  quint64 generation_=0;
  void hookSignals();
};
