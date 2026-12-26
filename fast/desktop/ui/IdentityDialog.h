#pragma once
#include <QSettings>
#include <QTimer>
#include <QJsonObject>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QRegularExpressionValidator>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>

namespace LunaIdentity {
inline QJsonObject current(){
  QSettings s;
  return {{"name",s.value("identity/name").toString().trimmed()},
          {"custom",s.value("identity/custom",false).toBool()},
          {"role",s.value("identity/role","专属女仆").toString()},
          {"bond",s.value("identity/bond","主从兼同学").toString()}};
}
inline QString name(){
  const auto n=current()["name"].toString();
  return n.isEmpty()?QStringLiteral("朝日"):n;
}
inline bool edit(QWidget *parent,bool test=false){
  QDialog dlg(parent);
  if(test)dlg.setAttribute(Qt::WA_DontShowOnScreen);
  dlg.setWindowTitle("我的身份");
  dlg.setMinimumWidth(420);
  auto *form=new QFormLayout(&dlg);
  form->setSpacing(12);
  auto state=current();
  QComboBox mode,role,bond;
  mode.addItems({"C  ·  沿用朝日的身份","D  ·  自定义身份和关系"});
  mode.setCurrentIndex(state["custom"].toBool()?1:0);
  QLineEdit nick(state["name"].toString());
  nick.setPlaceholderText("留空使用朝日");
  nick.setMaxLength(24);
  role.addItems({"专属女仆","同学","朋友","管家","设计师"});
  bond.addItems({"主从兼同学","朋友","同学","青梅竹马","恋人"});
  for(auto *box:{&role,&bond}){
    box->setEditable(true);
    box->lineEdit()->setMaxLength(40);
    box->setCurrentText(state[box==&role?"role":"bond"].toString());
  }
  form->addRow("相处模式",&mode);
  form->addRow("我的名字",&nick);
  QLabel hint;
  hint.setWordWrap(true);
  form->addRow(&hint);
  form->addRow("我的身份",&role);
  form->addRow("我和露娜的关系",&bond);
  auto refresh=[&](int custom){
    form->setRowVisible(&role,custom);
    form->setRowVisible(&bond,custom);
    hint.setText(custom?"可以选择或直接输入简短身份和关系。":"你是露娜在樱公馆的专属女仆，也是她在菲莉亚女学院的同学。改名后仍保留这层关系。");
  };
  QObject::connect(&mode,&QComboBox::currentIndexChanged,&dlg,refresh);
  refresh(mode.currentIndex());
  auto *note=new QLabel("更改身份后会开始新对话。原有聊天记录和个人偏好仍保留。");
  note->setWordWrap(true);form->addRow(note);
  QDialogButtonBox actions(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
  actions.button(QDialogButtonBox::Save)->setText("保存");
  actions.button(QDialogButtonBox::Cancel)->setText("取消");
  form->addRow(&actions);
  QObject::connect(&actions,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
  QObject::connect(&actions,&QDialogButtonBox::accepted,&dlg,[&]{
    const auto n=nick.text().trimmed(),r=role.currentText().trimmed(),b=bond.currentText().trimmed();
    QRegularExpression valid(QStringLiteral("^[\\p{L}\\p{N}_ ・ー'･-]+$"));
    if((!n.isEmpty()&&!valid.match(n).hasMatch()) ||
       QStringList{"露娜","樱小路露娜","ルナ","桜小路ルナ"}.contains(n) ||
       (mode.currentIndex()&&(!valid.match(r).hasMatch()||!valid.match(b).hasMatch()))){
      QMessageBox::warning(&dlg,"请检查身份","请使用与露娜不同的称呼。自定义身份与关系请填写简短词组，避免特殊标点。");return;
    }
    QSettings s;
    s.setValue("identity/name",n);
    s.setValue("identity/custom",mode.currentIndex()==1);
    s.setValue("identity/role",r);
    s.setValue("identity/bond",b);
    dlg.accept();
  });
  if(test)QTimer::singleShot(0,&dlg,[&]{
    mode.setCurrentIndex(1);
    nick.setText("小白");
    role.setCurrentText("设计师");
    bond.setCurrentText("朋友");
    actions.button(QDialogButtonBox::Save)->click();
  });
  return dlg.exec()==QDialog::Accepted;
}
}
