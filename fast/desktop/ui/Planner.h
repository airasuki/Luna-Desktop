#pragma once
#include <QtWidgets>
#include "Companions.h"

// This window owns only local plans. Conversation history is managed separately.
class LunaPlanner : public QDialog {
public:
    struct Entry {
        QString id, title;
        QDateTime when;
        int repeatDays=0;
        bool event=false, done=false;
        QString note;
        int lead=10, stage=0;
    };
    Companions *pet;
    QSettings settings;
    QList<Entry> items;
    QTimer alarm, screenTimer;
    QPointer<QNetworkReply> voiceRequest;
    QTabWidget *tabs=new QTabWidget;
    QLabel *clockFace=new QLabel;
    QLabel *phaseLabel=new QLabel;
    QLabel *progress=new QLabel;
    QPushButton *start=new QPushButton;
    QPushButton *reset=new QPushButton("重置");
    QSpinBox *work=new QSpinBox;
    QSpinBox *pauseMinutes=new QSpinBox;
    QCheckBox *speak=new QCheckBox("露娜语音提醒");
    QCheckBox *enabled=new QCheckBox("启用定时提醒与日程通知");
    QTreeWidget *list=new QTreeWidget;
    QComboBox *filter=new QComboBox;
    QDateEdit *day=new QDateEdit(QDate::currentDate());
    bool resting=false;
    qint64 deadline=0, remaining=0;
    QCheckBox *natural=new QCheckBox("DeepSeek 情境对话");
    QCheckBox *focusTalk=new QCheckBox("番茄钟搭话");
    QMap<QDate,QPair<int,qint64>> stats;
    QDateEdit *statsDate=new QDateEdit(QDate::currentDate());
    qint64 segmentStart=0;
    QDate praised;
    QString timerCue;
    qint64 nextSpeech=0;
    QString lastNotice, lastFocusOpening;
    QLabel *status=new QLabel;
    bool preparing=false;
    QComboBox *subjects=new QComboBox;
    QLineEdit *topic=nullptr;
    std::function<void()> openLife;
    QString activeTopic;
    void refreshTopics(){
        QSignalBlocker block(subjects);
        QSignalBlocker typing(topic);
        auto value=topic->text();
        auto names=settings.value("recentTopics").toStringList();
        for(const auto &e:items)if(e.event&&!e.done&&e.when.date()==QDate::currentDate())names<<e.title;
        names<<QStringList{"学习","数学分析","C++","英语","复习","阅读","编程","作业","工作"};
        names.removeDuplicates();subjects->clear();subjects->addItems(names);
        subjects->setCurrentIndex(-1);topic->setText(value);
    }
    void commitTopic(){
        QString next=topic->text().trimmed();
        if(next==activeTopic)return;
        if(segmentStart&&deadline>now()){
            auto stamp=now();account(stamp);segmentStart=stamp;
        }
        activeTopic=next;
        auto names=settings.value("recentTopics").toStringList();
        names.removeAll(next);if(!next.isEmpty())names.prepend(next);
        settings.setValue("recentTopics",names.mid(0,10));
        save();
    }

    explicit LunaPlanner(Companions *owner):QDialog(owner->host),pet(owner){
        setWindowTitle("露娜 · 番茄钟与日程");
        setAttribute(Qt::WA_QuitOnClose,false);
        resize(625,480);
        settings.beginGroup("planner39");
        setStyleSheet(
          "QDialog{background:#f5f7fc;color:#203253} QLabel,QCheckBox{color:#273b61}"
          "QTabWidget::pane{background:white;border:1px solid #dce2ef;border-radius:8px}"
          "QTabBar::tab{padding:10px 22px;background:#e6ebf7;color:#475779}"
          "QTabBar::tab:selected{background:#fff;color:#304ead}"
          "QPushButton{padding:7px 14px;border-radius:6px;background:#e7edfb;color:#25417c}"
          "QPushButton:hover{background:#d6e2ff} QPushButton:disabled{color:#8895b3}"
          "QPushButton#primary{background:#385bbc;color:white;padding:9px 22px}"
          "QTreeWidget,QSpinBox,QDateEdit,QComboBox{background:white;color:#182b49;padding:5px;border:1px solid #ccd5e7;border-radius:5px}"
          "QTreeWidget::item{padding:6px} QTreeWidget::item:selected{color:#172c58;background:#e3ebff}");
        auto layout=new QVBoxLayout(this);
        layout->setContentsMargins(18,18,18,15);
        layout->addWidget(tabs);
        buildTimer();
        buildList();
        auto footer=new QHBoxLayout;
        footer->addWidget(enabled);
        footer->addWidget(focusTalk);
        footer->addStretch();
        footer->addWidget(natural);
        footer->addWidget(speak);
        layout->addLayout(footer);
        status->setTextFormat(Qt::PlainText);
        status->setWordWrap(true);
        layout->addWidget(status);
        auto hint=new QLabel("露娜运行时提醒，重启后补发到期事项。开启情境对话会把相关标题、时间、进度、上次提醒及已允许的感知和记忆发给 DeepSeek，消耗 API 额度。");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        restore();activeTopic=topic->text();refreshTopics();
        connect(enabled,&QCheckBox::toggled,this,[this]{changed();});
        connect(natural,&QCheckBox::toggled,this,[this]{changed();});
        connect(focusTalk,&QCheckBox::toggled,this,[this]{
            if(!focusTalk->isChecked())timerCue.clear();
            changed();
        });
        connect(speak,&QCheckBox::toggled,this,[this]{changed();});
        alarm.setSingleShot(true);
        connect(&alarm,&QTimer::timeout,this,[this]{dispatch();});
        connect(&screenTimer,&QTimer::timeout,this,[this]{drawTime();});
        connect(tabs,&QTabWidget::currentChanged,this,[this]{drawTime();});
        drawTime();
        drawList();
        schedule();
    }

    void openPanel(){
        refreshTopics();showNormal();
        raise();
        activateWindow();
        drawTime();
        drawList();
    }
    void hideEvent(QHideEvent *event) override {
        screenTimer.stop();
        QDialog::hideEvent(event);
    }
    static qint64 now(){return QDateTime::currentSecsSinceEpoch();}
    static QDateTime nextTime(QDateTime due,int days,QDateTime current){
        if(days<=0||due>current)return due;
        auto jumps=due.date().daysTo(current.date())/days;
        auto next=due.addDays(jumps*days);
        return next>current?next:next.addDays(days);
    }
    void restore(){
        topic->setText(settings.value("topic").toString());
        enabled->setChecked(settings.value("enabled",true).toBool());
        speak->setChecked(settings.value("speak",true).toBool());
        work->setValue(settings.value("work",25).toInt());
        pauseMinutes->setValue(settings.value("pause",5).toInt());
        resting=settings.value("resting",false).toBool();
        deadline=settings.value("end",0).toLongLong();
        remaining=settings.value("remaining",0).toLongLong();
        natural->setChecked(settings.value("natural",true).toBool());
        focusTalk->setChecked(settings.value("focusTalk",true).toBool());
        segmentStart=settings.value("segment",0).toLongLong();
        praised=settings.value("praised").toDate();
        timerCue=settings.value("cue").toString();
        lastNotice=settings.value("lastNotice").toString();
        auto history=settings.value("stats").toMap();
        for(auto it=history.cbegin();it!=history.cend();++it){
            auto pair=it.value().toList();
            if(pair.size()==2)stats[QDate::fromString(it.key(),Qt::ISODate)]={pair[0].toInt(),pair[1].toLongLong()};
        }
        auto array=QJsonDocument::fromJson(settings.value("entries").toByteArray()).array();
        for(auto v:array){
            auto row=v.toObject();
            Entry item{row["id"].toString(),row["title"].toString(),
                       QDateTime::fromString(row["time"].toString(),Qt::ISODate),
                       row["days"].toInt(),row["event"].toBool(),row["done"].toBool(),row["note"].toString(),row["lead"].toInt(),row["stage"].toInt()};
            if(item.when.isValid()&&!item.id.isEmpty())items.append(item);
        }
    }
    void save(){
        settings.setValue("topic",topic->text());
        settings.setValue("enabled",enabled->isChecked());
        settings.setValue("speak",speak->isChecked());
        settings.setValue("work",work->value());
        settings.setValue("pause",pauseMinutes->value());
        settings.setValue("resting",resting);
        settings.setValue("end",deadline);
        settings.setValue("remaining",remaining);
        settings.setValue("natural",natural->isChecked());
        settings.setValue("focusTalk",focusTalk->isChecked());
        settings.setValue("segment",segmentStart);
        settings.setValue("praised",praised);
        settings.setValue("cue",timerCue);
        settings.setValue("lastNotice",lastNotice);
        QVariantMap history;
        for(auto it=stats.cbegin();it!=stats.cend();++it)
            history.insert(it.key().toString(Qt::ISODate),QVariantList{it.value().first,it.value().second});
        settings.setValue("stats",history);
        QJsonArray rows;
        for(const auto& e:items)
            rows.append(QJsonObject{{"id",e.id},{"title",e.title},{"lead",e.lead},{"stage",e.stage},
                {"time",e.when.toString(Qt::ISODate)},{"days",e.repeatDays},
                {"event",e.event},{"done",e.done},{"note",e.note}});
        settings.setValue("entries",QJsonDocument(rows).toJson(QJsonDocument::Compact));
        settings.sync();
    }
    void changed(){
        preparing=false;
        if(voiceRequest){
            auto old=voiceRequest;
            voiceRequest=nullptr;
            old->abort();
        }
        save();
        drawTime();
        drawList();
        schedule();
    }
    void buildTimer(){
        auto page=new QWidget;
        tabs->addTab(page,"番茄钟");
        auto layout=new QVBoxLayout(page);
        layout->setContentsMargins(24,15,24,15);
        phaseLabel->setStyleSheet("font-size:18px;font-weight:600;color:#3554a5");
        clockFace->setStyleSheet("font-size:60px;font-weight:600;color:#203763");
        for(auto label:{phaseLabel,clockFace,progress}){
            label->setAlignment(Qt::AlignCenter);
            layout->addWidget(label);
        }
        subjects->setEditable(true);subjects->setInsertPolicy(QComboBox::NoInsert);
        topic=subjects->lineEdit();topic->setPlaceholderText("选择主题或直接输入，计时中也能修改");
        topic->setMaxLength(80);layout->addWidget(subjects);
        connect(subjects,&QComboBox::activated,this,[this]{commitTopic();});
        connect(topic,&QLineEdit::editingFinished,this,[this]{commitTopic();});
        statsDate->setCalendarPopup(true);
        statsDate->setDisplayFormat("yyyy-MM-dd");
        auto history=new QHBoxLayout;
        history->addStretch();
        history->addWidget(new QLabel("每日记录"));
        history->addWidget(statsDate);
        auto today=new QPushButton("今天");
        history->addWidget(today);
        auto daily=new QPushButton("每日活动");
        history->addWidget(daily);
        connect(daily,&QPushButton::clicked,this,[this]{if(openLife)openLife();});
        history->addStretch();
        layout->addLayout(history);
        connect(today,&QPushButton::clicked,this,[this]{statsDate->setDate(QDate::currentDate());});
        connect(statsDate,&QDateEdit::dateChanged,this,[this]{drawTime();});
        auto controls=new QHBoxLayout;
        controls->addStretch();
        start->setObjectName("primary");
        controls->addWidget(start);
        controls->addWidget(reset);
        controls->addStretch();
        layout->addLayout(controls);
        auto durations=new QHBoxLayout;
        durations->addStretch();
        work->setRange(1,180);
        pauseMinutes->setRange(1,60);
        for(auto box:{work,pauseMinutes}){
            durations->addWidget(new QLabel(box==work?"专注":"休息"));
            box->setSuffix(" 分钟");
            durations->addWidget(box);
            connect(box,&QSpinBox::valueChanged,this,[this]{
                if(isVisible()){save();drawTime();}
            });
        }
        durations->addStretch();
        layout->addLayout(durations);
        auto info=new QLabel("专注结束自动休息，休息结束后由你开始下一轮。");
        info->setAlignment(Qt::AlignCenter);
        layout->addWidget(info);
        connect(start,&QPushButton::clicked,this,[this]{
            commitTopic();auto n=now();
            if(deadline){
                if(deadline<=n)return;
                account(n);
                timerCue.clear();
                remaining=deadline-n;
                deadline=0;
            }else{
                if(!remaining&&!resting&&focusTalk->isChecked())timerCue="开始专注";
                else timerCue.clear();
                deadline=n+(remaining?remaining:duration());
                if(!resting)segmentStart=n;
                remaining=0;
            }
            changed();
        });
        connect(reset,&QPushButton::clicked,this,[this]{
            account(now());
            timerCue.clear();
            deadline=remaining=0;
            resting=false;
            changed();
        });
    }
    int duration()const{return 60*(resting?pauseMinutes:work)->value();}
    void drawTime(){
        auto left=deadline?qMax<qint64>(0,deadline-now()):(remaining?remaining:duration());
        clockFace->setText(QString("%1:%2").arg(left/60,2,10,QChar('0')).arg(left%60,2,10,QChar('0')));
        QString mode=resting?"休息":"专注";
        phaseLabel->setText(deadline&&!left?"时间到 · 等待露娜提醒":remaining?mode+"已暂停":mode);
        start->setText(deadline?"暂停":remaining?"继续":"开始"+mode);
        start->setEnabled(!deadline||left>0);

        work->setEnabled(!deadline&&!remaining);
        pauseMinutes->setEnabled(!deadline&&!remaining);
        auto date=statsDate->date();
        auto record=stats.value(date);
        if(segmentStart){
            auto from=qMax(segmentStart,date.startOfDay().toSecsSinceEpoch());
            auto to=qMin(qMin(deadline,now()),date.addDays(1).startOfDay().toSecsSinceEpoch());
            record.second+=qMax<qint64>(0,to-from);
        }
        progress->setText(QString("完成 %1 个番茄 · 专注 %2 分 %3 秒").arg(record.first).arg(record.second/60).arg(record.second%60));
        if(deadline&&isVisible()&&tabs->currentIndex()==0){if(!screenTimer.isActive())screenTimer.start(500);}
        else screenTimer.stop();
    }
    void buildList(){
        auto page=new QWidget;
        tabs->addTab(page,"日程与提醒");
        auto layout=new QVBoxLayout(page);
        auto top=new QHBoxLayout;
        layout->addLayout(top);
        filter->addItems({"今日计划","未来安排","待确认","全部","指定日期"});
        day->setCalendarPopup(true);
        day->setDisplayFormat("yyyy-MM-dd");
        top->addWidget(filter);
        top->addWidget(day);
        top->addStretch();
        auto button=[this](QHBoxLayout *row,QString text,auto action){
            auto b=new QPushButton(text);
            row->addWidget(b);
            connect(b,&QPushButton::clicked,this,action);
            return b;
        };
        button(top,"新日程",[this]{edit(-1,true);})->setObjectName("primary");
        button(top,"定时提醒",[this]{edit(-1,false);});
        list->setHeaderLabels({"时间","事项","状态"});
        list->setRootIsDecorated(false);
        list->header()->setSectionResizeMode(1,QHeaderView::Stretch);
        list->setColumnWidth(0,156);
        layout->addWidget(list);
        auto row=new QHBoxLayout;
        layout->addLayout(row);
        button(row,"完成 / 撤销",[this]{
            int i=selected();
            if(i<0)return;
            auto &e=items[i];
            e.done=!e.done;
            if(!e.done)e.stage=0;
            changed();
        });
        button(row,"修改",[this]{if(selected()>=0)edit(selected(),false);});
        button(row,"推迟 15 分钟",[this]{
            int i=selected();
            if(i<0||items[i].done)return;
            auto &e=items[i];
            e.when=qMax(e.when,QDateTime::currentDateTime()).addSecs(900);
            e.stage=0;
            changed();
        });
        row->addStretch();
        button(row,"删除",[this]{
            int i=selected();
            if(i>=0&&QMessageBox::question(this,"删除事项","确定删除选中的事项？")==QMessageBox::Yes){
                items.removeAt(i);
                changed();
            }
        });
        connect(list,&QTreeWidget::itemDoubleClicked,this,[this]{if(selected()>=0)edit(selected(),false);});
        connect(filter,&QComboBox::currentIndexChanged,this,[this]{drawList();});
        connect(day,&QDateEdit::dateChanged,this,[this]{filter->setCurrentIndex(4);drawList();});
    }
    int selected()const{
        auto row=list->currentItem();
        return row?row->data(0,Qt::UserRole).toInt():-1;
    }
    void drawList(){
        int index=selected();
        list->clear();
        auto today=QDate::currentDate();
        int mode=filter->currentIndex(),total=0,done=0;
        QList<int> order;
        for(int i=0;i<items.size();++i){
            const auto& e=items[i];
            auto date=e.when.date();
            if(date==today&&e.event){++total;if(e.done)++done;}
            if(mode==0&&date!=today)continue;
            if(mode==1&&e.when.toSecsSinceEpoch()<=now())continue;
            if(mode==2&&(e.done||!e.event||e.when.toSecsSinceEpoch()>now()))continue;
            if(mode==4&&date!=day->date())continue;
            order.append(i);
        }
        std::sort(order.begin(),order.end(),[this](int a,int b){return items[a].when<items[b].when;});
        for(int i:order){
            const auto &e=items[i];
            auto text=e.done?"已完成":e.event?(e.when.toSecsSinceEpoch()<=now()?"待确认":"计划中"):"待提醒";
            auto row=new QTreeWidgetItem(list,{e.when.toString("yyyy-MM-dd HH:mm"),e.title,text});
            row->setData(0,Qt::UserRole,i);
            row->setToolTip(1,e.title+"\n"+e.note);
            if(i==index)list->setCurrentItem(row);
        }
        status->setText(QString("今日计划 %1 / %2 已完成　%3").arg(done).arg(total).arg(lastNotice));
    }
    void edit(int index,bool event){
        Entry e;
        if(index>=0)e=items[index];
        else{
            e.event=event;
            e.id=QUuid::createUuid().toString();
            e.when=QDateTime::currentDateTime().addSecs(1800);
            if(filter->currentIndex()==4)e.when.setDate(day->date());
            e.lead=event?10:0;
        }
        QDialog dialog(this);
        dialog.setWindowTitle(e.event?"学习与日程":"定时提醒");
        dialog.setMinimumWidth(385);
        auto form=new QFormLayout(&dialog);
        auto title=new QLineEdit(e.title);
        title->setMaxLength(80);
        title->setPlaceholderText(e.event?"例如 复习数学分析第二章":"例如 去取快递");
        form->addRow("事项",title);
        auto time=new QDateTimeEdit(e.when);
        time->setCalendarPopup(true);
        time->setDisplayFormat("yyyy-MM-dd HH:mm");
        form->addRow("时间",time);
        auto note=new QLineEdit(e.note);
        note->setMaxLength(160);
        form->addRow("备注（仅本机）",note);
        auto lead=new QSpinBox(&dialog);
        lead->setRange(0,1440);
        lead->setSuffix(" 分钟");
        lead->setSpecialValueText("仅到点提醒");
        lead->setValue(e.lead);
        if(e.event)form->addRow("提前提醒",lead);else lead->hide();
        auto repeat=new QComboBox(&dialog);
        repeat->addItems({"仅一次","每天","每周"});
        repeat->setCurrentIndex(e.repeatDays==7?2:e.repeatDays);
        if(!e.event)form->addRow("重复",repeat);else repeat->hide();
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Save)->setText("保存");
        buttons->button(QDialogButtonBox::Cancel)->setText("取消");
        form->addRow(buttons);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            if(title->text().trimmed().isEmpty()){title->setFocus();return;}
            auto value=time->dateTime();
            value.setTime(QTime(value.time().hour(),value.time().minute()));
            if(!value.isValid()||(!e.event&&!e.done&&value.toSecsSinceEpoch()<=now())){
                QMessageBox::information(&dialog,"提醒时间","请选择有效的未来时间。");return;
            }
            if(e.when!=value){e.done=false;e.stage=0;}
            e.when=value;
            e.title=title->text().trimmed();
            e.note=note->text();
            e.lead=e.event?lead->value():0;
            e.repeatDays=repeat->currentIndex()==2?7:repeat->currentIndex();
            dialog.accept();
        });
        if(dialog.exec()!=QDialog::Accepted)return;
        if(index<0)items.append(e);
        else items[index]=e;
        refreshTopics();day->setDate(e.when.date());
        filter->setCurrentIndex(e.when.date()==QDate::currentDate()?0:4);
        changed();
    }
    void account(qint64 until){
        if(!segmentStart)return;
        until=qMin(until,deadline);
        while(segmentStart<until){
            auto date=QDateTime::fromSecsSinceEpoch(segmentStart).date();
            auto end=qMin(until,date.addDays(1).startOfDay().toSecsSinceEpoch());
            if(end<=segmentStart)break;
            pet->ledger({{"action","segment"},{"kind","专注"},{"title",activeTopic.isEmpty()?QString("专注"):activeTopic},
                         {"start",segmentStart},{"seconds",end-segmentStart},{"finished",end==deadline}});
            stats[date].second+=end-segmentStart;
            segmentStart=end;
        }
        segmentStart=0;
    }
    void advance(qint64 n){
        if(!deadline||deadline>n)return;
        if(!resting){
            account(deadline);
            ++stats[QDateTime::fromSecsSinceEpoch(deadline).date()].first;
            resting=true;
            deadline+=duration();
            timerCue="专注结束";
        }
        if(deadline<=n){
            resting=false;
            deadline=0;
            timerCue="休息结束";
        }
        if(!focusTalk->isChecked())timerCue.clear();
        changed();
    }
    struct Cue {
        QString reason,title;
        int index=-1,stage=0;
    };
    Cue due(qint64 n){
        if(!timerCue.isEmpty())return {timerCue,topic->text()};
        if(!enabled->isChecked())return {};
        auto today=QDateTime::fromSecsSinceEpoch(n).date();
        int total=0,done=0;
        Cue candidate;
        for(int i=0;i<items.size();++i){
            const auto &e=items[i];
            if(e.event&&e.when.date()==today){++total;if(e.done)++done;}
            if(e.done)continue;
            auto delay=n-e.when.toSecsSinceEpoch();
            if(!e.event){
                if(delay>=0)return {"定时提醒",e.title,i,1};
                continue;
            }
            if(delay>=600&&e.stage<3&&delay<86400)candidate={"计划待确认",e.title,i,3};
            else if(delay>=0&&delay<600&&e.stage<2&&(e.stage==0||e.lead>=5))candidate={"计划开始",e.title,i,2};
            else if(delay<0&&delay>=-60*e.lead&&e.stage==0)candidate={"计划将近",e.title,i,1};
        }
        if(!candidate.reason.isEmpty())return candidate;
        if(total&&total==done&&praised!=today)return {"今日完成",""};
        return {};
    }
    void schedule(){
        pet->plannerBusy=preparing||(deadline&&!resting)||nextSpeech>now();
        alarm.stop();
        if(deadline||!timerCue.isEmpty()||nextSpeech>now()||preparing)alarm.start(1000);
        else if(enabled->isChecked()&&!items.isEmpty()){
            if(!due(now()).reason.isEmpty()){alarm.start(1500);return;}
            for(const auto &e:items)if(!e.done&&(!e.event||e.stage<3)&&e.when.toSecsSinceEpoch()>now()-86400){
                alarm.start(4000);return;
            }
        }
    }
    bool unavailable(){
        return pet->pending||pet->locked||pet->awayStart||pet->busy()||(pet->quiet&&pet->num("policy",1)!=0);
    }
    void dispatch(){
        auto n=now();
        advance(n);
        schedule();
        if(preparing||n<nextSpeech)return;
        auto cue=due(n);
        if(cue.reason.isEmpty()||unavailable())return;
        if(cue.stage==3&&deadline&&!resting)return;
        auto current=QDateTime::fromSecsSinceEpoch(n);
        auto date=current.date();
        int total=0,done=0;
        QStringList nearby;
        for(auto &e:items)if(e.event&&e.when.date()==date){
            ++total;
            if(e.done)++done;
            if(nearby.size()<3&&((cue.reason=="今日完成")||(!e.done&&qAbs(e.when.toSecsSinceEpoch()-n)<=1800)))
                nearby<<e.when.toString("HH:mm ")+e.title;
        }
        auto record=stats.value(date);
        auto elapsed=segmentStart?qMax<qint64>(0,n-qMax(segmentStart,date.startOfDay().toSecsSinceEpoch())):0;
        QString info=QString("本地%1，今日计划完成%2/%3，今日番茄%4，专注累计%5分钟，本轮设置专注%6分钟休息%7分钟，%8，剩余%9秒")
            .arg(current.toString("yyyy-MM-dd HH:mm")).arg(done).arg(total).arg(record.first).arg((record.second+elapsed)/60)
            .arg(work->value()).arg(pauseMinutes->value()).arg(deadline?(resting?"休息中":"专注中"):remaining?"暂停中":"未计时")
            .arg(deadline?deadline-n:remaining);
        if(cue.index>=0)info+="，事项时间"+items[cue.index].when.toString("yyyy-MM-dd HH:mm");
        if(!nearby.isEmpty())info+="，今日相关计划（不代表正在做）"+nearby.join("、");
        int gen=pet->generation;
        auto finish=[this,cue,gen,date](QString zh,QString mood,QUrl url){
            preparing=false;
            if(due(now()).reason!=cue.reason||gen!=pet->generation||unavailable()||(deadline&&deadline<=now())||date!=QDate::currentDate()){
                nextSpeech=now()+6;schedule();return;
            }
            if(cue.index>=0){
                auto &e=items[cue.index];
                e.stage=cue.stage;
                if(!e.event){
                    if(e.repeatDays)e.when=nextTime(e.when,e.repeatDays,QDateTime::currentDateTime());
                    else e.done=true;
                }
            }else if(cue.reason=="今日完成")praised=date;
            else timerCue.clear();
            if(zh.isEmpty()){zh=cue.reason+" · "+cue.title;mood="<E:serious>";}
            lastNotice=zh;
            if(cue.reason=="开始专注")lastFocusOpening=zh;
            pet->greeting=zh;
            nextSpeech=now()+18;
            changed();
            pet->present(zh,mood,pet->quiet?QUrl():url);
        };
        if(!natural->isChecked()){finish({},{},{});return;}
        preparing=true;
        schedule();
        QJsonObject data{{"reason",cue.reason},{"title",cue.title},{"progress",info},{"previous",pet->on("recall")?(cue.reason=="开始专注"?lastFocusOpening:lastNotice).left(120):QString()},
          {"environment",pet->context().left(1500)},{"recall",pet->on("recall")},
          {"prompt_version",QSettings().value("prompt_version_38","1.3").toString()}};
        QNetworkRequest req(QUrl(qApp->arguments().contains("--check-planner")?
            "http://127.0.0.1:18739/companion/plan":"http://127.0.0.1:8000/companion/plan"));
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("X-Luna-Desktop","1");
        req.setTransferTimeout(23000);
        auto reply=pet->net.post(req,QJsonDocument(data).toJson());
        voiceRequest=reply;
        connect(reply,&QNetworkReply::finished,this,[this,reply,finish,gen]{
            reply->deleteLater();
            if(voiceRequest!=reply)return;
            voiceRequest=nullptr;
            auto obj=QJsonDocument::fromJson(reply->readAll()).object();
            auto ja=obj["sentence"].toString(),zh=obj["subtitle"].toString(),mood=obj["emotion"].toString();
            if(ja.isEmpty()||zh.isEmpty()||!speak->isChecked()||pet->quiet||gen!=pet->generation||unavailable()){
                finish(zh,mood,{});return;
            }
            QUrl u("http://127.0.0.1:9880/speak");
            QUrlQuery q;q.addQueryItem("text",ja);q.addQueryItem("text_lang","ja");u.setQuery(q);
            QNetworkRequest request(u);request.setTransferTimeout(12000);
            auto t=pet->net.get(request);
            voiceRequest=t;
            connect(t,&QNetworkReply::finished,this,[this,t,finish,zh,mood]{
                t->deleteLater();
                if(voiceRequest!=t)return;
                voiceRequest=nullptr;
                auto path=QJsonDocument::fromJson(t->readAll()).object()["url"].toString();
                finish(zh,mood,path.startsWith("/audio/")?QUrl("http://127.0.0.1:9880"+path):QUrl());
            });
        });
    }
};
