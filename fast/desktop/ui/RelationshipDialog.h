#pragma once
#include "ApiDialog.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QCheckBox>
#include <QProgressBar>
#include <QSpinBox>
#include <QVBoxLayout>

class RelationshipDialog : public QDialog {
  QNetworkAccessManager net;
  QJsonObject initial;
  QComboBox mode;
  QProgressBar progress;
  QLabel title,stage,info;
  QCheckBox natural{"自然发展"},hidden{"隐藏具体分数"};
  QCheckBox dating{"已在对话中互相同意交往"};
  QSpinBox score;
  QPushButton save{"保存"},reset{"重置关系"},cancel{"取消"};
  void refresh(){
    const int n=score.value();
    const bool together=dating.isChecked();
    const QStringList labels={"疏远","普通","熟悉","亲近","爱慕"};
    progress.setValue(n);
    progress.setVisible(!hidden.isChecked());
    score.setVisible(!hidden.isChecked());
    dating.setEnabled(together || initial["dating"].toBool() || n>=80);
    mode.setEnabled(together);
    stage.setText("当前阶段　"+(together ? "已交往 · "+mode.currentText() : labels.at(qMin(n/20,4))));
    info.setText(together ? (mode.currentIndex()==1 ? "已交往。私下也保留主人与专属女仆的互动，露娜更主动。" : "已交往。私下以恋人身份平等相处，公馆职务不变。") :
      "好感度达到 80 并且双方同意交往后，勾选交往并选择相处模式。");
  }
  void request(QJsonObject o){

    QNetworkRequest req(QUrl("http://127.0.0.1:8000/relationship"));
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("X-Luna-Desktop","1");
    req.setTransferTimeout(15000);
    setEnabled(false);
    auto *rep=net.post(req,QJsonDocument(o).toJson());
    connect(rep,&QNetworkReply::finished,this,[this,rep,o]{
      rep->deleteLater();setEnabled(true);
      auto result=QJsonDocument::fromJson(rep->readAll()).object();
      if(rep->error()!=QNetworkReply::NoError || !result.contains("score")){
        info.setText(result["detail"].toString("无法连接关系服务，请检查本地服务并重新打开。"));
        if(initial.isEmpty()){save.setEnabled(false);reset.setEnabled(false);}
        return;
      }
      if(o["action"]!="read"){accept();return;}
      initial=result;
      score.setValue(result["score"].toInt());
      natural.setChecked(result["natural"].toBool());
      mode.setCurrentIndex(result["mode"]=="主仆"?1:0);
      hidden.setChecked(result["hidden"].toBool());
      dating.setChecked(result["dating"].toBool());
      refresh();
    });
  }
public:
  explicit RelationshipDialog(QWidget *parent):QDialog(parent){
    setWindowTitle("露娜  |  关系设置");
    setMinimumWidth(420);
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(20,18,20,18);layout->setSpacing(12);
    title.setTextFormat(Qt::PlainText);
    title.setText("朝日　·　露娜的专属女仆兼同学");
    layout->addWidget(&title);
    stage.setStyleSheet("font-size:18px;font-weight:bold;");
    stage.setText("正在读取…");layout->addWidget(&stage);
    auto *amount=new QHBoxLayout;layout->addLayout(amount);
    progress.setRange(0,100);progress.setTextVisible(false);
    progress.setStyleSheet("QProgressBar{border:0;background:#dcdde5;border-radius:5px;height:10px} QProgressBar::chunk{background:#b76484;border-radius:5px}");
    score.setRange(0,100);score.setSuffix(" / 100");score.setToolTip("手动调整好感度");
    amount->addWidget(&progress,1);amount->addWidget(&score);
    layout->addWidget(&natural);layout->addWidget(&hidden);
    natural.setToolTip("每四轮最多评价一次，每天最多增加 5 点。关闭后保留已有分数。");
    layout->addWidget(&dating);
    mode.addItems({"恋人","主仆"});
    mode.setObjectName("datingMode");
    layout->addWidget(new QLabel("交往后的相处模式"));
    layout->addWidget(&mode);
    connect(&mode,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    info.setWordWrap(true);layout->addWidget(&info);
    auto *bar=new QHBoxLayout;layout->addLayout(bar);
    bar->addWidget(&reset);bar->addStretch();bar->addWidget(&cancel);bar->addWidget(&save);
    reset.setAutoDefault(false);cancel.setAutoDefault(false);save.setDefault(true);
    connect(&score,&QSpinBox::valueChanged,this,[this]{refresh();});
    for(auto *box:{&hidden,&dating})connect(box,&QCheckBox::toggled,this,[this]{refresh();});
    connect(&cancel,&QPushButton::clicked,this,&QDialog::reject);
    connect(&reset,&QPushButton::clicked,this,[this]{
      if(QMessageBox::question(this,"重置关系","恢复本模式初始好感度并取消自然发展中确认的恋人状态？聊天记录和记忆将保留。",
          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
        request({{"action","reset"},{"confirmed",true}});
    });
    connect(&save,&QPushButton::clicked,this,[this]{
      if(!initial["dating"].toBool() && dating.isChecked() && score.value()<80){
        info.setText("好感度达到 80 后才能确认交往。");return;
      }
      if(initial["dating"].toBool()!=dating.isChecked() &&
        QMessageBox::question(this,"确认关系",dating.isChecked()?"确认你和露娜都已同意交往？":"确认结束恋人关系？",
          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
      QJsonObject changes{{"action","save"},{"confirmed",true},{"natural",natural.isChecked()},
        {"mode",mode.currentText()},{"hidden",hidden.isChecked()},{"dating",dating.isChecked()}};
      if(score.value()!=initial["score"].toInt())changes["score"]=score.value();
      request(changes);
    });
    request({{"action","read"}});
  }
};
