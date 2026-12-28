#include "BackendClient.h"
#include <QPushButton>
#include "../ui/ApiDialog.h"
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUuid>
#include <QCoreApplication>

BackendClient::BackendClient(QObject* parent)
  : QObject(parent),
    nam_(new QNetworkAccessManager(this)) {}

void BackendClient::setLlmBaseUrl(const QUrl& base) { llmBaseUrl_ = base; }
void BackendClient::setTtsBaseUrl(const QUrl& base) { ttsBaseUrl_ = base; }
void BackendClient::setTextLang(const QString& l)   { textLang_   = l;   }

void BackendClient::submit(const QString& userText) {
  if (!llmBaseUrl_.isValid()) {
    emit error(QStringLiteral("LLM base URL not configured"));
    return;
  }
  pendingUser_.clear();
  pendingEmotion_.clear();
  pendingSentence_.clear();
  pendingEchoText_.clear();

  pendingUser_ = userText;
  emit status(QStringLiteral("LUNA …"));
  emit emotionAvailable("<E:thinking>");


  QUrl url = llmBaseUrl_.resolved(QUrl(QStringLiteral("/chat/stream")));
  QNetworkRequest req(url);
  req.setRawHeader("X-Luna-Desktop","1");
  req.setTransferTimeout(85000);
  req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
  QJsonObject payload{{QStringLiteral("user"), userText},{"prefetch_audio",true}};
  if (!QCoreApplication::arguments().contains("--smoke") || QCoreApplication::arguments().contains("--check-session")) {
    static const QString session=QUuid::createUuid().toString();
    QSettings settings;

    payload["session"]=session;


    payload["prompt_version"]=settings.value("prompt_version_38","1.2").toString();
    payload["cloud_recall"]=settings.value("cloud_recall",false).toBool();
    payload["temperature"]=settings.value("chat_temperature",0.6).toDouble();
    payload["auto_temperature"]=settings.value("auto_temperature",false).toBool();
    payload["depth"]=settings.value("memory_depth",2).toInt();
    payload["window"]=settings.value("recent_turns",12).toInt();
    payload["semantic"]=settings.value("semantic_notes",true).toBool();
    payload["persist"]=settings.value("save_history",true).toBool();
    payload["diary"]=payload["persist"].toBool() && settings.value("daily_diary",true).toBool();
    payload["auto_memory"]=payload["persist"].toBool() && settings.value("auto_memory",true).toBool();
  }
  if(!environment.isEmpty()) payload["environment"]=environment;
  if(!previousGreeting.isEmpty()) payload["previous_greeting"]=previousGreeting;
  previousGreeting.clear(); environment.clear();
  auto* rep = nam_->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
  connect(rep,&QNetworkReply::readyRead,this,[this,rep]{
    while (rep->canReadLine()) {
      const auto obj = QJsonDocument::fromJson(rep->readLine()).object();
      if (obj.contains("error")) {
        rep->setProperty("failure",obj.value("error").toString());
        continue;
      }
      const QString line=obj.value("sentence").toString();
      if (line.isEmpty()) continue;
      const QString token=obj.value("emotion").toString().trimmed();
      if (!token.isEmpty() && token!=pendingEmotion_) {
        pendingEmotion_=token;
        emit emotionAvailable(token);
      }
      if (line!=pendingSentence_) {
        pendingSentence_=line;
        emit status(line);
      }
      if (obj.value("done").toBool()) {
        rep->setProperty("complete",true);
        rep->setProperty("subtitle",obj.value("subtitle").toString());
        rep->setProperty("save_failed",obj.value("save_failed").toBool());
        rep->setProperty("audio",obj.value("audio_url").toString());
      }
    }
  });
  connect(rep, &QNetworkReply::finished, this, [this, rep]{ handleLlmReply(rep); });
}

void BackendClient::handleLlmReply(QNetworkReply* rep) {
  rep->deleteLater();

  if (rep->error() != QNetworkReply::NoError) {
    emit error(QStringLiteral("LLM error: %1").arg(rep->errorString()));
    return;
  }

  if (!rep->property("complete").toBool() || pendingSentence_.trimmed().isEmpty()) {
    const auto msg = rep->property("failure").toString();
    emit error(msg.isEmpty()? QStringLiteral("Incomplete reply") : msg);
    return;
  }
  pendingEchoText_ = rep->property("subtitle").toString().trimmed();
  if (pendingEchoText_.isEmpty()) pendingEchoText_ = pendingSentence_;
  if (rep->property("save_failed").toBool()) pendingEchoText_+="（记录保存失败）";
  const QString audio=rep->property("audio").toString();
  if (audio.startsWith("/audio/")) {
    BackendResult r;
    r.echoText=pendingEchoText_;
    r.audioUrl=resolveMaybeRelative(ttsBaseUrl_,audio);
    emit ready(r);
    return;
  }
  // Kick off TTS on the spoken line
  QUrl tts = ttsBaseUrl_.resolved(QUrl(QStringLiteral("/speak")));
  QUrlQuery q;
  q.addQueryItem(QStringLiteral("text"), pendingSentence_);
  q.addQueryItem(QStringLiteral("text_lang"), textLang_);
  tts.setQuery(q);

  QNetworkRequest request(tts);
  request.setTransferTimeout(15000);
  auto* ttsRep = nam_->get(request);
  connect(ttsRep, &QNetworkReply::finished, this, [this, ttsRep]{ handleTtsReply(ttsRep); });
}

void BackendClient::handleTtsReply(QNetworkReply* rep) {
  rep->deleteLater();

  BackendResult r;
  r.echoText = pendingEchoText_;   // GUI text only

  if (rep->error() != QNetworkReply::NoError) {
    r.echoText += QStringLiteral("  🔇");
    emit ready(r);                  // deliver text even if no audio
    return;
  }

  const QByteArray bytes = rep->readAll();
  QJsonParseError pe{};
  const QJsonDocument doc = QJsonDocument::fromJson(bytes, &pe);
  if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
    r.echoText += QStringLiteral("  🔇");
    emit ready(r);
    return;
  }

  const auto obj   = doc.object();
  const bool ok    = obj.value(QStringLiteral("ok")).toBool(true);
  const QString u  = obj.value(QStringLiteral("url")).toString();
  const QString p  = obj.value(QStringLiteral("path")).toString();
  r.sampleRate     = obj.value(QStringLiteral("sample_rate")).toInt(0);

  if (!u.isEmpty()) r.audioUrl  = resolveMaybeRelative(ttsBaseUrl_, u);
  if (!p.isEmpty()) r.localFile = QUrl::fromLocalFile(p);

  if (!ok && !r.audioUrl.isValid() && !r.localFile.isValid()) {
    r.echoText += QStringLiteral("  🔇");
  }

  emit ready(r);
}

QUrl BackendClient::resolveMaybeRelative(const QUrl& base, const QString& maybe) {
  if (maybe.isEmpty()) return {};
  const QUrl u(maybe);
  return u.isRelative() ? base.resolved(u) : u;
}
