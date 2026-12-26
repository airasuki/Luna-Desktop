#pragma once
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QComboBox>
#include <QSettings>
#include <QTimer>
#include <QJsonObject>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QDir>
#include <QSaveFile>
#include <QVBoxLayout>
#include <QRegularExpression>
#include <windows.h>
#include <wincrypt.h>

namespace LunaKey {
inline QString path(){
  return QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("LunaSama/desktop.dpapi");
}
inline bool store(QByteArray key,const QString &file){
  DATA_BLOB src{DWORD(key.size()),reinterpret_cast<BYTE*>(key.data())}, enc{};
  const bool encrypted=CryptProtectData(&src,L"Luna desktop",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&enc);
  key.fill(0);
  if(!encrypted)return false;
  QSaveFile out(file);
  bool ok=QDir().mkpath(QFileInfo(file).absolutePath()) && out.open(QIODevice::WriteOnly)
    && out.write(reinterpret_cast<const char*>(enc.pbData),enc.cbData)==enc.cbData && out.commit();
  LocalFree(enc.pbData);
  return ok;
}
inline void edit(QWidget *parent){
  QDialog dialog(parent);
  dialog.setWindowTitle("露娜  |  DeepSeek 设置");
  dialog.setMinimumWidth(460);
  auto *layout=new QVBoxLayout(&dialog);
  layout->setContentsMargins(22,20,22,20);layout->setSpacing(14);
  const bool saved=QFileInfo::exists(path());
  auto *title=new QLabel(saved?"DeepSeek API Key · 已保存":"首次使用 · 填写 DeepSeek API Key");
  title->setStyleSheet("font-size:17px;font-weight:bold;");
  layout->addWidget(title);
  auto *note=new QLabel("对话使用 DeepSeek Flash，费用由你的 API 账户承担。消息、近期上下文、命中的记忆和关系设定会发送给 DeepSeek。开启自然发展后，每四轮最多额外评估一次好感度。语音在本机生成。");
  note->setWordWrap(true);layout->addWidget(note);
  auto *link=new QLabel("<a href='https://platform.deepseek.com/api_keys'>前往 DeepSeek 官方平台创建密钥</a>");
  link->setOpenExternalLinks(true);layout->addWidget(link);
  QLineEdit input;
  input.setEchoMode(QLineEdit::Password);
  input.setPlaceholderText(saved?"输入新密钥以替换，取消则保持原样":"粘贴 sk- 开头的 API Key");
  input.setMaxLength(256);
  layout->addWidget(&input);
  QLabel message("使用当前 Windows 账户加密保存，首次对话时验证。");
  message.setWordWrap(true);layout->addWidget(&message);
  auto *row=new QHBoxLayout;layout->addLayout(row);
  QPushButton clear("清除密钥"),cancel("取消"),save("保存");
  row->addWidget(&clear);row->addStretch();row->addWidget(&cancel);row->addWidget(&save);
  clear.setEnabled(saved);clear.setAutoDefault(false);cancel.setAutoDefault(false);save.setDefault(true);
  QObject::connect(&cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
  QObject::connect(&clear,&QPushButton::clicked,&dialog,[&]{
    if(QMessageBox::question(&dialog,"清除密钥","清除本机保存的客户端密钥？聊天记录和记忆会保留。",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(!QFile::remove(path())){message.setText("清除失败，请检查文件权限。");return;}
    dialog.accept();
  });
  QObject::connect(&save,&QPushButton::clicked,&dialog,[&]{
    auto value=input.text().trimmed();
    if(!QRegularExpression("^sk-[A-Za-z0-9_-]{12,}$").match(value).hasMatch()){
      message.setText("格式不正确，请粘贴完整的 DeepSeek API Key。");return;
    }
    if(!store(value.toLatin1(),path())){message.setText("密钥加密保存失败，请检查文件权限。");return;}
    input.clear();dialog.accept();
  });
  dialog.exec();
}
}
