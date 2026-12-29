#pragma once
#include "Planner.h"
class LifePage: public QWidget {
    LunaPlanner *planner;
    QDateEdit *day=new QDateEdit(QDate::currentDate());
    QTabWidget *pages=new QTabWidget;
    QLineEdit *title=new QLineEdit;
    QSpinBox *minutes=new QSpinBox;
    QCheckBox *specific=new QCheckBox("指定开始时间");
    QTimeEdit *start=new QTimeEdit(QTime::currentTime());
    QLabel *totals=new QLabel;
    QLabel *status=new QLabel;
    QListWidget *rows=new QListWidget;
    QListWidget *events=new QListWidget;
    QPlainTextEdit *summary=new QPlainTextEdit;
    QPlainTextEdit *diary=new QPlainTextEdit;
    QPlainTextEdit *natural=new QPlainTextEdit;
    QSpinBox *days=new QSpinBox;
    QMap<QString,QCheckBox*> options;
    QString loaded;
    bool busy=false;
    QVBoxLayout *tab(QString name){
        auto *w=new QWidget;pages->addTab(w,name);return new QVBoxLayout(w);
    }
    static QHBoxLayout *row(QVBoxLayout *v){
        auto h=new QHBoxLayout;v->addLayout(h);return h;
    }
    template<class F> void button(QHBoxLayout *layout,QString text,F fn){
        auto b=new QPushButton(text);layout->addWidget(b);connect(b,&QPushButton::clicked,this,fn);
    }
    QString date()const{return day->date().toString(Qt::ISODate);}
    bool confirm(QString text){return QMessageBox::question(this,"每日活动",text,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;}
    bool draft(){return summary->document()->isModified()||diary->document()->isModified();}
    void add(){
        if(title->text().trimmed().isEmpty()){title->setFocus();return;}
        QJsonObject item{{"title",title->text().trimmed()},{"seconds",60*minutes->value()}};
        if(specific->isChecked()){
            auto a=QDateTime(day->date(),start->time()).toSecsSinceEpoch();
            item["start"]=a;
            for(int i=0;i<rows->count();++i){
                auto old=rows->item(i)->data(Qt::UserRole).toJsonObject();
                auto b=old["start"].toInteger();
                if(b&&a<b+old["seconds"].toInt()&&b<a+60*minutes->value()){
                    if(!confirm("这段时间与现有活动重叠。统计时优先使用本次补录，保留原始明细。继续吗？"))return;
                    break;
                }
            }
        }
        request("add",{{"items",QJsonArray{item}}});
    }
    void eventDialog(QJsonObject e){
        QDialog dlg(this);dlg.setWindowTitle("重要事件与约定");
        auto form=new QFormLayout(&dlg);
        auto body=new QLineEdit(e["body"].toString());body->setMaxLength(180);body->setMinimumWidth(330);
        auto due=new QDateEdit(e["due"].isString()?QDate::fromString(e["due"].toString(),Qt::ISODate):QDate::currentDate());
        due->setCalendarPopup(true);
        auto state=new QComboBox;state->addItems({"待后续","完成","取消","过期","已询问"});
        if(!e.isEmpty())state->setCurrentText(e["state"].toString());
        form->addRow("事件",body);form->addRow("约定日",due);form->addRow("状态",state);
        form->addRow(new QLabel("到期后最多保留两天供追问。需要准时通知请使用定时提醒。"));
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form->addRow(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        if(dlg.exec()==QDialog::Accepted)request("event",{{"id",e["id"].toInt()},{"body",body->text()},
            {"due",due->date().toString(Qt::ISODate)},{"state",state->currentText()}});
    }
    void preview(QJsonArray array){
        if(array.isEmpty()){status->setText("没有识别到活动，请补充时长。");return;}
        QDialog dlg(this);dlg.resize(490,360);dlg.setWindowTitle("确认补录 · 双击可修改，时长为 0 的行跳过");
        auto layout=new QVBoxLayout(&dlg);
        auto table=new QTableWidget(array.size(),2);table->setHorizontalHeaderLabels({"活动","分钟"});
        table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
        layout->addWidget(table);
        for(int i=0;i<array.size();++i){
            auto o=array[i].toObject();
            table->setItem(i,0,new QTableWidgetItem(o["title"].toString()));
            table->setItem(i,1,new QTableWidgetItem(QString::number(o["minutes"].toInt())));
        }
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        if(dlg.exec()!=QDialog::Accepted)return;
        QJsonArray checked;
        for(int i=0;i<table->rowCount();++i){
            int count=table->item(i,1)->text().toInt();
            if(count>0&&count<=1440)checked.append(QJsonObject{{"title",table->item(i,0)->text()},{"seconds",count*60}});
        }
        if(!checked.isEmpty())request("add",{{"items",checked}});
    }
    void request(QString action,QJsonObject data={}){
        if(busy)return;
        data["action"]=action;data["day"]=date();
        if(action=="draft"||action=="diary"){
            if(!confirm("将当天活动及补录、日程标题、已保存的总结和相关聊天发给 DeepSeek 生成草稿，覆盖本页未保存的文字。继续吗？"))return;
            QJsonArray plans;
            for(auto &e:planner->items)if(e.event&&e.when.date()==day->date())plans.append(QJsonObject{{"事项",e.title},{"已勾选",e.done}});
            data["plans"]=plans;
        }
        QNetworkRequest req(QUrl("http://127.0.0.1:8000/life"));
        req.setRawHeader("X-Luna-Desktop","1");req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setTransferTimeout(45000);
        auto *r=planner->pet->net.post(req,QJsonDocument(data).toJson());
        busy=true;pages->setEnabled(false);day->setEnabled(false);
        status->setText("处理中…");
        connect(this,&QObject::destroyed,r,&QNetworkReply::abort);
        connect(r,&QNetworkReply::finished,r,&QObject::deleteLater);
        connect(r,&QNetworkReply::finished,this,[this,r,action]{
            busy=false;pages->setEnabled(true);day->setEnabled(true);
            auto v=QJsonDocument::fromJson(r->readAll()).object();
            if(r->error()||v.isEmpty()){
                status->setText(v["detail"].toString("读取失败，请检查本机对话服务。"));
                if(!loaded.isEmpty()){QSignalBlocker b(day);day->setDate(QDate::fromString(loaded,Qt::ISODate));}
                return;
            }
            status->setText(action=="list"?"记录保存在本机。补录未指定时间时单独统计。":"已更新");
            if(action=="parse"){preview(v["items"].toArray());return;}
            if(action=="draft"||action=="diary"){
                auto box=action=="draft"?summary:diary;
                box->setPlainText(v["draft"].toString());box->document()->setModified(true);
                status->setText("这是草稿，修改确认后请保存。");return;
            }
            bool switching=loaded!=date();loaded=date();
            if(switching||!summary->document()->isModified()||action=="save"||action=="removeSummary")summary->setPlainText(v["summary"].toString());
            if(switching||!diary->document()->isModified()||action=="saveDiary"||action=="removeDiary")diary->setPlainText(v["diary"].toString());
            if(action=="add"){title->clear();natural->clear();}
            rows->clear();events->clear();
            auto insert=[](QListWidget *list,QString label,QJsonObject o){
                auto item=new QListWidgetItem(label,list);item->setData(Qt::UserRole,o);item->setToolTip(label);
            };
            QMap<QString,int> counts;
            for(auto j:v["rows"].toArray()){
                auto o=j.toObject();auto stamp=o["start"].toInteger();
                QString at=stamp?QDateTime::fromSecsSinceEpoch(stamp).toString("HH:mm"):"未定时";
                if(o["finished"].toInt())counts[o["title"].toString()]++;
                insert(rows,at+"  "+o["kind"].toString()+"  "+o["title"].toString()+"  "+QString::number(o["seconds"].toInt()/60.0,'f',1)+" 分  "+o["exe"].toString(),o);
            }
            QStringList parts;
            for(QString key:QStringList{"timed","extra"}){
                auto group=v[key].toObject();
                for(QString t:group.keys()){
                    auto label=(key=="extra"?QString("补录 "):QString())+t+" "+QString::number(group[t].toInt()/60.0,'f',1)+"分";
                    if(key=="timed"&&counts.value(t))label+=QString(" (%1 个番茄)").arg(counts[t]);
                    parts<<label;
                }
            }
            totals->setText(parts.isEmpty()?"这一天还没有记录":parts.join("  ·  "));
            for(auto j:v["events"].toArray()){
                auto o=j.toObject();
                insert(events,o["state"].toString()+"  "+o["due"].toString("日期未定")+"  "+o["body"].toString()+"  ·  截止 "+o["expires"].toString(),o);
            }
            auto prefs=v["settings"].toObject();
            for(auto k:options.keys())options[k]->setChecked(prefs[k].toInt()!=0);
            days->setValue(prefs["days"].toInt(30));
        });
    }
public:
    explicit LifePage(LunaPlanner *owner):planner(owner){
        auto l=new QVBoxLayout(this);
        auto top=row(l);day->setCalendarPopup(true);day->setDisplayFormat("yyyy-MM-dd");
        day->setMaximumDate(QDate::currentDate());
        top->addWidget(day);
        button(top,"今天",[this]{if(!busy)day->setDate(QDate::currentDate());});
        button(top,"刷新",[this]{request("list");});
        top->addStretch();
        l->addWidget(pages,1);l->addWidget(status);
        status->setTextFormat(Qt::PlainText);status->setWordWrap(true);
        auto act=tab("时间记录");
        totals->setTextFormat(Qt::PlainText);totals->setWordWrap(true);totals->setMaximumHeight(70);
        act->addWidget(totals);act->addWidget(rows,1);
        auto buttons=row(act);
        button(buttons,"修改主题与时长",[this]{
            if(!rows->currentItem())return;
            auto o=rows->currentItem()->data(Qt::UserRole).toJsonObject();
            bool ok=false;
            QString text=QInputDialog::getText(this,"纠正活动","名称",QLineEdit::Normal,o["title"].toString(),&ok);
            if(!ok)return;
            int mins=QInputDialog::getInt(this,"纠正活动","时长（分钟）",qMax(1,o["seconds"].toInt()/60),1,1440,1,&ok);
            if(ok)request("correct",{{"id",o["id"]},{"title",text},{"minutes",mins}});
        });
        button(buttons,"删除选中记录",[this]{
            if(rows->currentItem()&&confirm("删除这条活动明细？"))request("remove",{{"id",rows->currentItem()->data(Qt::UserRole).toJsonObject()["id"]}});
        });
        auto kinds=row(act);
        for(auto s:QStringList{"上课","学习","运动","睡眠","吃饭","外出","阅读","工作"})button(kinds,s,[this,s]{title->setText(s);});
        auto inputs=row(act);title->setPlaceholderText("输入活动或点选上方类别");title->setMaxLength(80);
        minutes->setRange(1,1440);minutes->setValue(60);minutes->setSuffix(" 分钟");
        start->setDisplayFormat("HH:mm");start->setEnabled(false);
        connect(specific,&QCheckBox::toggled,start,&QWidget::setEnabled);
        inputs->addWidget(title);inputs->addWidget(minutes);inputs->addWidget(specific);inputs->addWidget(start);
        button(inputs,"添加",[this]{add();});
        auto quick=row(act);
        for(int m:{15,30,60,120,180})button(quick,QString::number(m)+"分",[this,m]{minutes->setValue(m);});
        connect(title,&QLineEdit::returnPressed,this,[this]{add();});
        auto batch=row(act);
        natural->setMaximumHeight(55);natural->setPlaceholderText("批量补录：上午上课三小时，下午打球一小时");
        batch->addWidget(natural);button(batch,"DeepSeek 整理",[this]{request("parse",{{"body",natural->toPlainText()}});});
        for(bool book:{false,true}){
            auto v=tab(book?"日记编辑":"每日总结");
            v->addWidget(new QLabel(book?"露娜第一人称日记。写下的感受不会当成你的事实。":"确认后再加入记忆。同一日期再次保存会更新原记录。"));
            auto box=book?diary:summary;
            box->setPlaceholderText("可以直接填写，也可以先生成草稿。");v->addWidget(box);
            auto bar=row(v);
            button(bar,"生成草稿",[this,book]{request(book?"diary":"draft");});
            button(bar,book?"保存日记":"保存并加入记忆",[this,book,box]{request(book?"saveDiary":"save",{{"body",box->toPlainText()}});});
            button(bar,"删除",[this,book]{if(confirm("确认删除所选日期的内容？"))request(book?"removeDiary":"removeSummary");});
        }
        auto ev=tab("跨天事项");
        ev->addWidget(new QLabel("跨天记忆 · 在「权限与保留」开启。到期停止跟进，过期超过 30 天清理。"));
        ev->addWidget(events);
        auto bar=row(ev);
        button(bar,"添加约定",[this]{eventDialog({});});
        button(bar,"修改或结束",[this]{if(events->currentItem())eventDialog(events->currentItem()->data(Qt::UserRole).toJsonObject());});
        button(bar,"删除",[this]{
            if(events->currentItem()&&confirm("删除这条跟进记录？原始聊天仍保留。"))request("event",{{"id",events->currentItem()->data(Qt::UserRole).toJsonObject()["id"]},{"delete",true}});
        });
        auto opt=tab("权限与保留");
        auto check=[&](QString key,QString text){options[key]=new QCheckBox(text);opt->addWidget(options[key]);};
        check("remember","开启跨天记忆与总结检索（自动提取还需开启自动记忆）");
        check("proactive","允许主动延续历史话题（还需允许主动对话使用记忆）");
        check("share","当我询问时允许把当日统计发给 DeepSeek");
        check("voiceDiary","自动日记使用露娜口吻（需开启每天写日记，使用 DeepSeek）");
        auto retention=row(opt);retention->addWidget(new QLabel("活动明细保留天数（含专注，不影响已保存总结）"));
        days->setRange(1,365);days->setValue(30);retention->addWidget(days);
        auto hint=new QLabel("记录应用请到「插件管理 → 应用感知」开启本地历史。时长相交时优先手动记录，其次专注，再计应用。跨天关怀最多每天一次，不保证准时，请另设重要提醒。");
        hint->setWordWrap(true);opt->addWidget(hint);
        auto save=row(opt);
        button(save,"保存设置",[this]{
            QJsonObject p{{"days",days->value()}};
            for(auto key:options.keys())p[key]=options[key]->isChecked();
            if(confirm("缩短保留期将立即清除超期活动明细，确认保存？"))request("settings",p);
        });
        button(save,"清空应用明细",[this]{if(confirm("清空所有日期的应用记录？"))request("clearApps");});
        opt->addStretch();
        connect(day,&QDateEdit::dateChanged,this,[this]{
            if(draft()&&!confirm("切换日期会放弃未保存的草稿，继续？")){
                QSignalBlocker b(day);day->setDate(QDate::fromString(loaded,Qt::ISODate));return;
            }
            request("list");
        });
    }
    void showEvent(QShowEvent *e) override{
        QWidget::showEvent(e);
        if(loaded.isEmpty())request("list");
    }
};
