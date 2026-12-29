#pragma once
#include <QDateEdit>
#include <QTimeEdit>
#include <QTimer>
#include <QPlainTextEdit>
#include <functional>
inline QNetworkReply* bookPost(QNetworkAccessManager* net,QJsonObject data){
    QNetworkRequest req(QUrl("http://127.0.0.1:8000/book"));
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("X-Luna-Desktop","1");
    req.setTransferTimeout(90000);
    return net->post(req,QJsonDocument(data).toJson());
}
inline void startDiaryTimer(QWidget *parent){
    auto net=new QNetworkAccessManager(parent);
    auto timer=new QTimer(net);
    auto tick=[net]{
        QSettings s;
        if(!s.value("daily_diary",true).toBool()||!s.value("save_history",true).toBool()||net->property("busy").toBool())return;
        net->setProperty("busy",true);
        auto r=bookPost(net,{{"action","tick"},{"at",s.value("diary_at","23:00").toString()},{"extra",s.value("diary_extra",false).toBool()}});
        QObject::connect(r,&QNetworkReply::finished,net,[net,r]{net->setProperty("busy",false);r->deleteLater();});
    };
    QObject::connect(timer,&QTimer::timeout,net,tick);
    timer->start(60000); QTimer::singleShot(5000,net,tick);
}
class DiaryPanel:public QDialog{
    QNetworkAccessManager net;
    QDateEdit first{QDate::currentDate()},last{QDate::currentDate()};
    QCheckBox rewrite{"重写已有日记（保护手改版）"},extra{"附带总结与活动时长"};
    QPlainTextEdit body;
    QLabel info;
    QPushButton start{"生成预览"},save{"保存并继续"},skip{"跳过"},stop{"停止"},restore{"恢复起始日上一版"};
    QDate day;
    QString key;
    int tokens=0;
    bool active=false;
    void state(bool running,bool preview=false){
        active=running;
        for(QWidget* w:QList<QWidget*>{&first,&last,&extra,&rewrite,&start,&restore})w->setEnabled(!running);
        save.setEnabled(preview);skip.setEnabled(preview);stop.setEnabled(running);
        body.setReadOnly(!preview);
    }
    void send(QString action){
        state(true);
        auto r=bookPost(&net,{{"action",action},{"day",day.toString(Qt::ISODate)},{"extra",extra.isChecked()},
            {"rewrite",rewrite.isChecked()},{"key",key},{"body",body.toPlainText()}});
        connect(r,&QNetworkReply::finished,this,[this,r,action]{
            auto result=QJsonDocument::fromJson(r->readAll()).object();r->deleteLater();
            if(!active)return;
            if(r->error()||result.isEmpty()){
                info.setText(day.toString(Qt::ISODate)+" "+result["detail"].toString("请求失败，可从当天重试"));
                state(false);return;
            }
            if(action=="restore"){info.setText("已恢复，请刷新日记");state(false);return;}
            tokens+=result["tokens"].toInt();
            info.setText(day.toString(Qt::ISODate)+"  "+result["status"].toString("预览 · 可编辑")+"  累计 "+QString::number(tokens)+" tokens");
            if(result.contains("key")){
                key=result["key"].toString();body.setPlainText(result["body"].toString());state(true,true);return;
            }
            advance();
        });
    }
    void advance(){
        body.clear();
        day=day.addDays(1);
        if(day>last.date()){state(false);info.setText(info.text()+" · 已结束");return;}
        first.setDate(day);send("preview");
    }
public:
    DiaryPanel(QWidget *parent):QDialog(parent){
        setWindowTitle("露娜日记 · 按天补写");resize(640,490);
        auto layout=new QVBoxLayout(this);
        layout->addWidget(new QLabel("逐天发送所选日期的已保存聊天给 DeepSeek，每天一次。预览后再保存。"));
        auto dates=new QHBoxLayout;layout->addLayout(dates);
        for(auto x:{&first,&last}){x->setCalendarPopup(true);x->setMaximumDate(QDate::currentDate());dates->addWidget(x);}
        dates->addWidget(&restore);
        auto row=new QHBoxLayout;layout->addLayout(row);
        row->addWidget(&rewrite);row->addWidget(&extra);
        layout->addWidget(&body);layout->addWidget(&info);
        auto bar=new QHBoxLayout;layout->addLayout(bar);
        for(auto b:{&start,&save,&skip,&stop})bar->addWidget(b);
        connect(&start,&QPushButton::clicked,this,[this]{
            if(first.date()>last.date()){info.setText("起始日期晚于结束日期");return;}
            tokens=0;day=first.date();info.setText("正在生成…");send("preview");
        });
        connect(&restore,&QPushButton::clicked,this,[this]{
            if(QMessageBox::question(this,"恢复","与上一次备份交换？")==QMessageBox::Yes){day=first.date();send("restore");}
        });
        connect(&save,&QPushButton::clicked,this,[this]{send("commit");});
        connect(&skip,&QPushButton::clicked,this,[this]{advance();});
        connect(&stop,&QPushButton::clicked,this,[this]{reject();});
        state(false);
    }
};

