#pragma once
#include <QtWidgets/QDialog>
#include <QSlider>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QMessageBox>
#include <QSettings>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTabWidget>
#include <QInputDialog>
#include "ApiDialog.h"
#include "DiaryPanel.h"
#include "RelationshipDialog.h"

class MemoryDialog : public QDialog {
  QNetworkAccessManager net;
  QSettings settings;
  QSlider depth{Qt::Horizontal};
  QCheckBox semantic{"语义检索 · 中日文联想"};
  QLabel availability;
  QLabel info,notice;
  QCheckBox save{"保存聊天记录"},allow{"允许手动写入"},automatic{"自动记忆"};
  QListWidget history,facts,notes,diaries,rolling;
  QCheckBox diary{"每天写日记"};
  QLineEdit search;
  QPushButton createNote{"新增记忆"},editNote{"编辑选中记忆"},excerpt{"摘录到记忆库"};
  QComboBox field,value;
  QPushButton prev{"上一页"},next{"下一页"},pin{"记住选中的陈述"},add{"预览并记住"};
  QJsonObject choices;
  QJsonArray rows;
  int page=0;

  QJsonObject pendingReview;
  void showReview(QJsonObject data) {
    QDialog dlg(this);
    dlg.setWindowTitle("历史记忆预览 · 尚未写入");
    auto *box=new QVBoxLayout(&dlg);
    auto items=data["items"].toArray();
    auto *hint=new QLabel(QString("共 %1 条记录，分析 %2 条。勾选要保存的记忆，可先逐条编辑。")
        .arg(data["total"].toInt()).arg(data["used"].toInt()));
    if(items.isEmpty())hint->setText("没有找到合适的候选记忆。");
    else if(!allow.isChecked())hint->setText("当前仅预览。请在对话与记忆中开启「允许手动写入」后再保存。");
    box->addWidget(hint);
    auto *list=new QListWidget;
    list->setWordWrap(true);list->setSpacing(5);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    box->addWidget(list);
    auto render=[](const QJsonObject &o){
      return "【"+o["kind"].toString()+"】"+o["text"].toString()+"\n原话："+o["quote"].toString();
    };
    for(auto v:items){
      auto o=v.toObject();
      auto *line=new QListWidgetItem(render(o),list);
      line->setFlags(line->flags()|Qt::ItemIsUserCheckable);
      line->setCheckState(o["checked"].toBool()?Qt::Checked:Qt::Unchecked);
    }
    auto *bar=new QHBoxLayout;box->addLayout(bar);
    auto *all=new QPushButton("全选"),*none=new QPushButton("取消全选");
    auto *edit=new QPushButton("编辑当前项…"),*cancel=new QPushButton("取消");
    auto *commit=new QPushButton;
    for(auto *btn:{all,none,edit,cancel,commit})btn->setAutoDefault(false);
    bar->addWidget(all);bar->addWidget(none);bar->addWidget(edit);
    bar->addStretch();bar->addWidget(cancel);bar->addWidget(commit);
    auto refresh=[&]{
      int count=0;
      for(int i=0;i<list->count();++i)if(list->item(i)->checkState()==Qt::Checked)++count;
      commit->setText(QString("保存勾选项（%1）").arg(count));
      commit->setEnabled(allow.isChecked() && count>0);
      edit->setEnabled(allow.isChecked() && list->currentRow()>=0);
      all->setEnabled(count<list->count());none->setEnabled(count>0);
    };
    connect(list,&QListWidget::itemChanged,&dlg,refresh);
    connect(list,&QListWidget::currentRowChanged,&dlg,refresh);
    auto check=[&](Qt::CheckState state){
      {QSignalBlocker block(list);for(int i=0;i<list->count();++i)list->item(i)->setCheckState(state);}
      refresh();
    };
    connect(all,&QPushButton::clicked,&dlg,[&]{check(Qt::Checked);});
    connect(none,&QPushButton::clicked,&dlg,[&]{check(Qt::Unchecked);});
    connect(edit,&QPushButton::clicked,&dlg,[&]{
      int i=list->currentRow();if(i<0)return;
      auto o=items.at(i).toObject();bool ok=false;
      auto value=QInputDialog::getMultiLineText(&dlg,"编辑候选记忆","2 至 120 字。编辑后自动勾选，点击保存才会写入。",
                  o["text"].toString(),&ok).simplified();
      if(!ok)return;
      if(value.toUcs4().size()<2 || value.toUcs4().size()>120){
        QMessageBox::warning(&dlg,"暂未修改","记忆长度应为 2 至 120 字。");return;
      }
      o["text"]=value;items[i]=o;
      list->item(i)->setText(render(o));list->item(i)->setCheckState(Qt::Checked);
    });
    connect(cancel,&QPushButton::clicked,&dlg,&QDialog::reject);
    connect(commit,&QPushButton::clicked,&dlg,&QDialog::accept);
    refresh();dlg.resize(700,520);
    if(dlg.exec()!=QDialog::Accepted || !allow.isChecked())return;
    QJsonArray picks;
    for(int i=0;i<items.size();++i){
      auto o=items.at(i).toObject();
      bool checked=list->item(i)->checkState()==Qt::Checked;
      o["checked"]=checked;items[i]=o;
      if(checked)picks.append(QJsonObject{{"key",o["id"]},{"value",o["text"]},{"kind",o["kind"]},{"ids",o["ids"]}});
    }
    if(picks.isEmpty())return;
    data["items"]=items;pendingReview=data;
    ask({{"action","batch_pick"},{"picks",picks},{"confirmed",true}});
  }

  void ask(QJsonObject obj) {
    QNetworkRequest req(QUrl("http://127.0.0.1:8000/memory"));
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("X-Luna-Desktop","1");
    req.setTransferTimeout(obj["action"].toString()=="rebuild"?0:obj["action"].toString()=="review"?1200000:30000);
    obj["page"]=page;
    setEnabled(false);
    notice.setText(obj["action"].toString()=="rebuild"?"正在分批重建记忆，请暂时不要聊天或编辑记忆…":"正在读取本机数据库…");
    auto *r=net.post(req,QJsonDocument(obj).toJson());
    connect(r,&QNetworkReply::finished,this,[this,r,obj]() mutable {
      r->deleteLater();
      setEnabled(true);
      const auto data=QJsonDocument::fromJson(r->readAll()).object();
      if(r->error()!=QNetworkReply::NoError || data.isEmpty()){
        notice.setText(data["detail"].toString("读取失败，请检查记忆服务后重新打开面板。"));
        if(obj["action"].toString()=="batch_pick"){
          QMessageBox::warning(this,"请检查保存结果",data["detail"].toString("未收到保存确认，可重新提交。重复内容会跳过。"));
          showReview(pendingReview);
        }
        return;
      }
      notice.setText("记录保存在本机，未加密。修改或删除记忆会重置短期上下文。");
      if(data.contains("backup"))QMessageBox::information(this,"重建完成",
        QString("已保存 %1 条记忆，原对话保留。旧数据库备份在 %2").arg(data["saved"].toInt()).arg(data["backup"].toString()));
      if(data.contains("items")){showReview(data);return;}
      if(data.contains("preview")){
        const auto prompt=QString("确认记住你的%1为“%2”？\n%3\n同类旧值将被替换。")
          .arg(obj["field"].toString(),obj["value"].toString(),data["preview"].toString());
        if(QMessageBox::question(this,"确认长期记忆",prompt,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes){
          obj["action"]="remember";obj["confirmed"]=true;ask(obj);
        }
        return;
      }
      const bool ready=data["semantic_ready"].toBool();
      semantic.setEnabled(ready);
      availability.setText(ready?"本地语义模型已就绪 · CPU":"语义模型未加载，使用关键词");
      choices=data["fields"].toObject();
      if(!field.count())field.addItems(choices.keys());
      rows=data["history"].toArray();
      history.clear();facts.clear();notes.clear();
      for(auto item:data["notes"].toArray()){
        auto a=item.toArray();
        auto *entry=new QListWidgetItem("【"+a[2].toString()+"】 "+a[3].toString()+"\n"+a[1].toString(),&notes);
        entry->setData(Qt::UserRole,a[0].toInt());
        entry->setData(Qt::UserRole+1,a[1].toString());
        entry->setToolTip(Qt::convertFromPlainText(a[4].toString()+(a[5].isNull()?"":"\n原聊天和记忆可分别删除")));
      }
      rolling.clear();
      for(auto item:data["rolling"].toArray()){
        auto a=item.toArray();
        auto *entry=new QListWidgetItem(a[1].toString()+"  ·  "+a[3].toString()+" 到期\n"+a[2].toString(),&rolling);
        entry->setData(Qt::UserRole,a[0].toInt());
      }
      diaries.clear();
      for(auto item:data["diaries"].toArray()){
        auto a=item.toArray();
        diaries.addItem(a[0].toString()+"  更新于 "+a[2].toString()+"\n"+a[1].toString());
      }
      if(data["pending"].toInt()>0)notice.setText("后台正在整理记忆与日记，稍后点击刷新。");
      if(!data["journal_error"].toString().isEmpty())notice.setText(data["journal_error"].toString());
      filterNotes(search.text());
      for(const auto &item:rows){
        auto a=item.toArray();
        auto label=a[1].toString()+(a[6].isArray()?"   · 可记住":"")+"\n我　"+a[2].toString()
          +"\n露娜　"+a[5].toString()+"\n"+a[4].toString();
        history.addItem(label);
        history.item(history.count()-1)->setToolTip(Qt::convertFromPlainText(a[3].toString()));
      }
      for(const auto &item:data["facts"].toArray()){
        auto a=item.toArray();
        facts.addItem((data["automatic"].toArray().contains(a[0])?QString("【自动】"):QString("【手动】"))+a[0].toString()+"　"+a[1].toString());
        facts.item(facts.count()-1)->setData(Qt::UserRole,a[0].toString());
      }
      prev.setEnabled(page>0);next.setEnabled(data["more"].toBool());
      auto action=obj["action"].toString();
      if(action=="batch_pick"){
        pendingReview={};search.clear();
        notice.setText(QString("已保存 %1 条记忆，跳过 %2 条重复内容。").arg(data["saved"].toInt()).arg(data["skipped"].toInt()));
      }
      if(action=="new")notice.setText("已开始新对话，长期记忆仍然保留。");
      if(action=="pick"||action=="note"||action=="edit")notice.setText("已保存到记忆库。悬停可核对记忆内容。");
      if(action=="drop")notice.setText("已删除这条记忆，聊天记录仍保留。");
      if(action=="remember")notice.setText("已保存到个人资料。");
    });
  }
  void preview(QString k,QString v,int id=0){
    if(allow.isChecked())ask({{"action","preview"},{"key",id},{"field",k},{"value",v}});
  }
  void removeData(QString action,QString description,int key=0,QString name={}){
    if(QMessageBox::question(this,"确认删除",description+"\n此操作无法撤销。",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    page=0;
    ask({{"action",action},{"key",key},{"field",name},{"confirmed",true}});
  }
  void describe(int n){
    const QStringList labels={"关闭 · 只保留最近对话","浅度 · 少量相关记忆","标准 · 按话题检索","深入 · 扩展检索范围"};
    info.setText("回忆深度　"+labels.at(n));
  }
  void filterNotes(QString q){
    for(int i=0;i<notes.count();++i)notes.item(i)->setHidden(!notes.item(i)->text().contains(q,Qt::CaseInsensitive));
    if(notes.currentItem()&&notes.currentItem()->isHidden())notes.setCurrentRow(-1);
  }
  void noteEditor(QString action,int key=0,QString text={}){
    bool ok=false;
    const QString prompt=action=="note"?"填写一句事实或经历，建议写明日期和人物。":
       "可修改为一句重要的事实或经历。删除原聊天会保留这条记忆。";
    auto body=QInputDialog::getMultiLineText(this,"保存到记忆库",prompt+"\n2 至 120 字，请勿填写密码或指令。",text,&ok).simplified();
    if(!ok)return;
    search.clear();
    ask({{"action",action},{"key",key},{"value",body},{"confirmed",true}});
  }
  void enableWrite(bool on){
    for(auto *b:{&pin,&add,&createNote,&editNote,&excerpt})b->setEnabled(on);
  }
public:
  QTabWidget *tabs;
  QFormLayout *appearance;
  explicit MemoryDialog(QWidget *parent):QDialog(parent){
    setWindowTitle("露娜设置");
    resize(780,580);
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(18,16,18,14);
    layout->setSpacing(10);
    auto *title=new QLabel("露娜设置");
    title->setStyleSheet("font-size:20px;font-weight:600;");
    layout->addWidget(title);
    tabs=new QTabWidget;layout->addWidget(tabs,1);
    auto *general=new QWidget;
    tabs->addTab(general,"对话与记忆");
    auto *settingsBox=new QVBoxLayout(general);
    settingsBox->setContentsMargins(18,18,18,16);
    settingsBox->setSpacing(14);
    auto *identityBar=new QHBoxLayout;
    auto *who=new QLabel;who->setTextFormat(Qt::PlainText);
    who->setText("朝日　·　露娜的专属女仆兼同学");
    identityBar->addWidget(who,1);
    auto *apiBtn=new QPushButton("DeepSeek 设置…");
    auto *relationBtn=new QPushButton("关系设置…");
    identityBar->addWidget(apiBtn);identityBar->addWidget(relationBtn);
    connect(apiBtn,&QPushButton::clicked,this,[this]{LunaKey::edit(this);});
    connect(relationBtn,&QPushButton::clicked,this,[this]{RelationshipDialog dialog(this);dialog.exec();});
    settingsBox->addLayout(identityBar);
    auto *styleRow=new QHBoxLayout;
    auto *version=new QComboBox;
    version->addItems({"V1.0","V1.1","V1.2","V1.3","V1.4"});
    version->setCurrentText("V"+settings.value("prompt_version_38","1.3").toString());
    connect(version,&QComboBox::currentTextChanged,this,[this](QString v){settings.setValue("prompt_version_38",v.mid(1));});
    auto *temperature=new QDoubleSpinBox;
    temperature->setRange(0,2);temperature->setDecimals(1);temperature->setSingleStep(0.1);
    temperature->setValue(settings.value("chat_temperature",0.6).toDouble());
    connect(temperature,&QDoubleSpinBox::valueChanged,this,[this](double v){settings.setValue("chat_temperature",v);});
    styleRow->addWidget(new QLabel("提示词"));styleRow->addWidget(version);
    styleRow->addSpacing(20);styleRow->addWidget(new QLabel("对话温度"));styleRow->addWidget(temperature);
    styleRow->addStretch();settingsBox->addLayout(styleRow);
    auto *recent=new QSpinBox;
    recent->setObjectName("recentTurns");
    recent->setRange(1,20);recent->setSuffix(" 轮");
    recent->setValue(settings.value("recent_turns",12).toInt());
    connect(recent,&QSpinBox::valueChanged,this,[this](int n){settings.setValue("recent_turns",n);});
    auto *contextRow=new QHBoxLayout;
    contextRow->addWidget(new QLabel("短期上下文"));contextRow->addWidget(recent);
    contextRow->addWidget(new QLabel("历史最多 6000 字符，超出时移除最早的整轮对话。"),1);
    settingsBox->addLayout(contextRow);
    settingsBox->addWidget(&info);
    depth.setRange(0,3);depth.setTickPosition(QSlider::TicksBelow);depth.setTickInterval(1);
    depth.setValue(settings.value("memory_depth",2).toInt());describe(depth.value());
    settingsBox->addWidget(&depth);
    connect(&depth,&QSlider::valueChanged,this,[this](int n){describe(n);settings.setValue("memory_depth",n);});
    semantic.setObjectName("semanticNotes");
    semantic.setChecked(settings.value("semantic_notes",true).toBool());
    connect(&semantic,&QCheckBox::toggled,this,[this](bool on){settings.setValue("semantic_notes",on);});
    auto *semRow=new QHBoxLayout;semRow->addWidget(&semantic);auto *deep=new QCheckBox("增强回忆（DeepSeek）");
    deep->setChecked(settings.value("cloud_recall",false).toBool());
    deep->setToolTip("需开启语义检索且回忆深度大于 0。每轮最多额外两次请求。");
    semRow->addWidget(deep);
    connect(deep,&QCheckBox::toggled,this,[this,deep](bool on){
      if(on && QMessageBox::question(this,"开启增强回忆？","开启后，每轮可能将当前问题及最多 100 条候选记忆（含手动记忆）发送给 DeepSeek 筛选。会增加 API 用量和等待时间。继续吗？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){
        QSignalBlocker guard(deep);deep->setChecked(false);return;
      }
      settings.setValue("cloud_recall",on);
    });
    semRow->addStretch();semRow->addWidget(&availability);
    settingsBox->addLayout(semRow);
    settingsBox->addWidget(new QLabel("回忆深度为 0 时不查询长期记忆。关闭语义检索后仍可按关键词查找。"));
    auto *options=new QHBoxLayout;settingsBox->addLayout(options);
    save.setChecked(settings.value("save_history",true).toBool());
    allow.setChecked(settings.value("allow_memory",true).toBool());enableWrite(allow.isChecked());
    automatic.setChecked(settings.value("auto_memory",true).toBool()&&save.isChecked());
    automatic.setEnabled(save.isChecked());
    automatic.setToolTip("DeepSeek 分批整理近期进展，次日分别筛选长期记忆和共同经历，再合并核对（日终每批三次请求）。明确要求优先处理，手动资料优先。会额外消耗 API 用量。");
    connect(&automatic,&QCheckBox::toggled,this,[this](bool on){settings.setValue("auto_memory",on);});
    connect(&save,&QCheckBox::toggled,this,[this](bool on){QSignalBlocker guard(&automatic);automatic.setEnabled(on);automatic.setChecked(on && settings.value("auto_memory",true).toBool());});
    diary.setChecked(settings.value("daily_diary",true).toBool());
    connect(&diary,&QCheckBox::toggled,this,[this](bool on){settings.setValue("daily_diary",on);});

    options->addWidget(&save);options->addWidget(&automatic);options->addWidget(&allow);
    connect(&save,&QCheckBox::toggled,this,[this](bool on){settings.setValue("save_history",on);});
    connect(&allow,&QCheckBox::toggled,this,[this](bool on){settings.setValue("allow_memory",on);enableWrite(on);});
    auto button=[this](QHBoxLayout *row,QString text,auto cb){
      auto *b=new QPushButton(text);row->addWidget(b);connect(b,&QPushButton::clicked,this,cb);
    };
    button(options,"新对话",[this]{ask({{"action","new"},{"confirmed",true}});});
    settingsBox->addStretch();
    settingsBox->addWidget(new QLabel("开关和轮数自动保存，下一条消息生效。关系设置需单独保存。"));
    auto *log=new QWidget,*mem=new QWidget;
    auto *book=new QWidget;
    tabs->addTab(log,"聊天记录");tabs->addTab(mem,"个人资料");tabs->addTab(book,"记忆库");
    auto *display=new QWidget;
    tabs->addTab(display,"外观与操作");
    auto *recentPage=new QWidget;
    tabs->addTab(recentPage,"近期记忆");
    auto *recentLayout=new QVBoxLayout(recentPage);
    recentLayout->addWidget(new QLabel("近期摘要保留三个自然日。同一事项更新进展，过期后自动清理。"));
    rolling.setWordWrap(true);
    recentLayout->addWidget(&rolling);
    auto *forgetRecent=new QPushButton("删除选中摘要");
    recentLayout->addWidget(forgetRecent);
    connect(forgetRecent,&QPushButton::clicked,this,[this]{
      if(auto *i=rolling.currentItem())removeData("drop_recent","删除这条近期摘要？原始聊天会保留。",i->data(Qt::UserRole).toInt());
    });
    auto *journalPage=new QWidget;
    tabs->addTab(journalPage,"露娜日记");
    auto *journalLayout=new QVBoxLayout(journalPage);
    auto clockRow=new QHBoxLayout;
    journalLayout->addLayout(clockRow);clockRow->addWidget(&diary);
    auto clockEdit=new QTimeEdit(QTime::fromString(settings.value("diary_at","23:00").toString(),"HH:mm"));
    clockEdit->setDisplayFormat("HH:mm");clockRow->addWidget(clockEdit);
    connect(clockEdit,&QTimeEdit::timeChanged,this,[this](QTime t){settings.setValue("diary_at",t.toString("HH:mm"));});
    auto more=new QCheckBox("附带总结与活动（需授权共享）");
    more->setChecked(settings.value("diary_extra",false).toBool());clockRow->addWidget(more);
    connect(more,&QCheckBox::toggled,this,[this](bool b){settings.setValue("diary_extra",b);});
    auto fill=new QPushButton("按天补写…");clockRow->addWidget(fill);
    connect(fill,&QPushButton::clicked,this,[this]{DiaryPanel dlg(this);dlg.exec();ask({{"action","list"}});});
    auto tip=new QLabel("自动写作需保存聊天，启动时补最近七天。默认本地摘录，想看露娜亲笔日记请到「每日活动 → 权限与保留」开启 DeepSeek 日记。日记不加入记忆。");
    tip->setWordWrap(true);journalLayout->addWidget(tip);
    diaries.setWordWrap(true);
    journalLayout->addWidget(&diaries);
    auto *refreshDiary=new QPushButton("刷新日记与记忆");
    journalLayout->addWidget(refreshDiary);
    connect(refreshDiary,&QPushButton::clicked,this,[this]{ask({{"action","list"}});});
    appearance=new QFormLayout(display);
    appearance->setContentsMargins(22,22,22,22);appearance->setSpacing(18);
    auto *n=new QVBoxLayout(book);
    search.setPlaceholderText("搜索内容、日期或来源（长期、共同经历、手动、聊天摘录）");
    n->addWidget(&search);
    notes.setWordWrap(true);notes.setSpacing(5);notes.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    n->addWidget(&notes);
    connect(&search,&QLineEdit::textChanged,this,[this](QString q){filterNotes(q);});
    auto *tools=new QHBoxLayout;n->addLayout(tools);
    tools->addWidget(&createNote);tools->addWidget(&editNote);button(tools,"重新整理历史记忆",[this]{
      if(QMessageBox::question(this,"整理历史记忆","将最近最多 300 轮朝日原话和露娜中文字幕发给 DeepSeek，分三类整理再合并核对，共六次请求。消耗 API 用量。只生成预览，不自动保存。继续吗？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
        ask({{"action","review"},{"confirmed",true}});
    });tools->addStretch();
    auto *rebuild=new QHBoxLayout;n->addLayout(rebuild);
    button(rebuild,"一键重建记忆库…",[this]{
      if(!allow.isChecked()){QMessageBox::information(this,"记忆权限","请先允许手动记忆。");return;}
      if(QMessageBox::question(this,"覆盖现有记忆？","将全部已保存的对话（朝日原话和露娜中文字幕）分批发送给 DeepSeek，每批 6 次请求，会产生 API 费用。长消息会截短。\n先在本地保留未加密的完整数据库备份，再替换近期记忆和全部记忆库笔记（含手写笔记）。原对话、个人资料和日记保留。整理期间请暂时不要聊天或编辑。继续吗？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
        ask({{"action","rebuild"},{"confirmed",true}});
    });rebuild->addStretch();
    connect(&createNote,&QPushButton::clicked,this,[this]{noteEditor("note");});
    connect(&editNote,&QPushButton::clicked,this,[this]{
      if(auto *i=notes.currentItem())noteEditor("edit",i->data(Qt::UserRole).toInt(),i->data(Qt::UserRole+1).toString());
    });
    button(tools,"删除选中记忆",[this]{
      if(auto *i=notes.currentItem())removeData("drop","删除这条记忆？聊天记录会保留。",i->data(Qt::UserRole).toInt());
    });
    auto *l=new QVBoxLayout(log);auto *m=new QVBoxLayout(mem);
    history.setWordWrap(true);history.setSpacing(6);history.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    l->addWidget(&history);auto *bar=new QHBoxLayout;l->addLayout(bar);
    bar->addWidget(&prev);bar->addWidget(&next);bar->addStretch();bar->addWidget(&pin);
    bar->addWidget(&excerpt);
    connect(&excerpt,&QPushButton::clicked,this,[this]{
      if(history.currentRow()<0){notice.setText("请先选一轮对话。");return;}
      auto a=rows.at(history.currentRow()).toArray();
      noteEditor("pick",a[0].toInt(),a[2].toString());
    });
    connect(&prev,&QPushButton::clicked,this,[this]{--page;ask({{"action","list"}});});
    connect(&next,&QPushButton::clicked,this,[this]{++page;ask({{"action","list"}});});
    connect(&pin,&QPushButton::clicked,this,[this]{
      auto row=rows.at(history.currentRow()).toArray(),pair=row.at(6).toArray();
      if(pair.isEmpty()){notice.setText("请选择标有“可记住”的资料，其他内容可用「摘录到记忆库」。");return;}
      preview(pair[0].toString(),pair[1].toString(),row[0].toInt());
    });
    button(bar,"删除选中记录",[this]{
      if(history.currentRow()>=0)removeData("delete","只删除这轮对话？已保存的记忆和日记会保留。",rows.at(history.currentRow()).toArray()[0].toInt());
    });
    m->addWidget(new QLabel("每类保留一条。自动资料会随明确的新信息更新，手动资料优先。其他内容请到记忆库添加。"));
    m->addWidget(&facts);
    auto *entry=new QHBoxLayout;m->addLayout(entry);
    entry->addWidget(&field);entry->addWidget(&value,1);entry->addWidget(&add);
    connect(&field,&QComboBox::currentTextChanged,this,[this](QString k){
      value.clear();auto opts=choices[k].toArray();value.setEditable(opts.isEmpty());
      for(auto item:opts)value.addItem(item.toString());
      if(value.isEditable())value.lineEdit()->setPlaceholderText(k=="生日"?"例如 3月21日":"你的昵称");
    });
    connect(&add,&QPushButton::clicked,this,[this]{preview(field.currentText(),value.currentText().trimmed());});
    auto *bottom=new QHBoxLayout;m->addLayout(bottom);
    button(bottom,"忘记选中记忆",[this]{
      if(facts.currentItem())removeData("forget","忘记这条记忆？聊天原文仍保留。",0,facts.currentItem()->data(Qt::UserRole).toString());
    });
    bottom->addStretch();
    button(bottom,"清空全部长期记忆",[this]{removeData("facts","清空个人资料和记忆库中的全部内容？");});
    layout->addWidget(&notice);
    auto *footer=new QHBoxLayout;layout->addLayout(footer);
    button(footer,"清空记录",[this]{removeData("history","只删除全部聊天记录？已保存的记忆、资料和日记会保留。");});
    button(footer,"清空记录和记忆",[this]{removeData("all","删除全部聊天记录、记忆、资料、日记和活动记录？");});
    footer->addStretch();button(footer,"完成",[this]{accept();});
    for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
    ask({{"action","list"}});
  }
};
inline void showMemoryDialog(QWidget *parent){MemoryDialog dialog(parent);dialog.exec();}

