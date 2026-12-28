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
  QWidget *volumeControl();
  void setVolume(int percent);   // 0..300

signals:
  void finished();               // End of media reached
  void error(const QString& msg);

private:
  QMediaPlayer*  player_ = nullptr;
  QAudioOutput*  audio_  = nullptr;

  QNetworkAccessManager downloads_;
  QBuffer wav_;
  int level_=80, applied_=100;
  void playWav(const QByteArray &bytes);
  quint64 generation_=0;
  void hookSignals();
};
