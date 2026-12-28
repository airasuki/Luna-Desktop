# 露娜桌宠 · Luna Desktop

[![老用户 · 下载更新工具](https://img.shields.io/badge/老用户-下载更新工具-168447?style=for-the-badge)](https://github.com/airasuki/Luna-Desktop/releases/latest/download/Luna-Update.cmd)

**[新用户 · 下载 Windows 完整版启动包](https://github.com/airasuki/Luna-Desktop/releases/download/v3.9.0/Luna-Windows.zip)**　·　[查看版本与校验值](https://github.com/airasuki/Luna-Desktop/releases/tag/v3.9.0)

用中文和露娜聊天，听她说日语，看中文字幕。按住 Alt 拖动她，用 Alt 加滚轮调整大小，右键换装、管理记忆或查看你们的关系。

## 3.9 安装和更新

- **首次使用**　[下载 Luna-Windows.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.9.0/Luna-Windows.zip)，解压到新的本地目录，双击 Luna.cmd。首次约 5 GB。单独运行更新工具只会显示安装指引。
- **已安装 3.5 至 3.8**　[重新下载 3.9 的 Luna-Update.cmd](https://github.com/airasuki/Luna-Desktop/releases/download/v3.9.0/Luna-Update.cmd)，放在原来的 Luna.cmd 同一目录。退出露娜，双击 Stop-Services.cmd，再双击新版更新工具按回车。3.6 可以直接升级，无需逐版更新或重下模型。升级后仍用原来的 Luna.cmd 启动。旧更新工具会拒绝带媒体组件的新补丁。
- **回退**　退出露娜和服务，再运行新版更新工具输入 2。保留 .luna-updates 目录。只恢复上一次更新前的程序文件。更新前建议备份 private，回退不会还原聊天、设置或数据库。不要把新启动包覆盖到旧版安装目录。
- 更新工具跟随 GitHub 最新正式版。仅支持本仓库已完成安装的 Windows 版。请勿删除原来的 .installed-* 安装标记。

## 3.9 更新内容

- 右键露娜打开「插件管理」。应用、标题、媒体、离开、时间、主动对话和智能免打扰七项默认关闭。支持自定义应用分类与可选的已安装应用扫描。媒体识别依赖播放器、浏览器和 Windows 提供的信号，静音或多标签页时可能误判。
- 右键露娜或托盘打开「番茄钟与日程」。自定义专注与休息时间，暂停、继续，按日查看记录。可编辑日程、完成任务、推迟提醒，支持一次、每天或每周的定时提醒。运行中才能提醒，隐藏或忙碌时可能延后。
- 情境提醒沿用现有人设，根据允许使用的近期对话区分安慰与玩笑，可能误判。未改普通聊天提示词。启用情境对话后，相关标题、时间、进度、获准的环境线索和记忆会发给 DeepSeek。备注仅本地。窗口标题可能含私人信息。自动分类会提交程序文件名。联网功能会消耗个人 API 额度。

## 3.8 更新内容

**3.8 版内修复**　历史记忆预览现已支持批量保存。已安装早期 3.8 的用户也可退出露娜，重新运行 Luna-Update.cmd 获取修复，版本号保持不变。

- **提示词 V1.2** 延续七种关系各自的分寸。减少“我准了”“这份夸奖我收下了”等套话，少报日期，尽量不在句末追加训话。保留露娜的任性、捉弄和主动关心。模型仍可能说出生硬或不准确的话。
- **重新整理历史记忆** 在「露娜设置 → 记忆库」中点击。确认后把最近最多 200 条用户消息按篇幅分批发给 DeepSeek，分别提取长期偏好和近期事件，再核对日期、更正与重复内容。可对照引用原话，勾选多条或全选，点击「保存勾选项」一次写入。可先编辑当前项，编辑后自动勾选。重复内容会跳过，取消预览不会写入。升级本身不重跑旧聊天，原来的日常自动记忆和日记开关保持不变。
- **增强回忆** 在「露娜设置 → 对话与记忆」中单独开启，默认关闭。需启用语义检索且回忆深度大于 0。先联想相关情境，再结合本地向量前 96 条和最多 4 条关键词结果，请 DeepSeek 筛选最多两条供回答参考。遇到服务错误时退回本地检索。人物和相似话题仍有可能混淆。
- **用量与隐私** 增强回忆每轮最多额外两次请求，发送当前问题和最多 100 条候选记忆，可能包括手动记忆。历史整理通常每批三次请求。两项都会增加费用和等待时间，敏感词过滤不能覆盖所有隐私，请按需使用。

### 提示词和温度

右键露娜 → 露娜设置 → 对话与记忆。七种关系都可切换 V1.0、V1.1 和 V1.2。首次启动 3.8 默认 V1.2，下一条消息生效。切换提示词保留聊天历史。两份桌宠使用同一 Windows 账户时可能共用这些设置。

对话温度默认 0.6，可手动设置为 0 到 2。自动调节默认关闭。开启后按本条消息的关键词判断，认真倾诉时降低 0.2，开玩笑时提高 0.1，其他情况保持原值。不会累加，也不影响日记和好感度评分。

## 第一次见面

首次启动会检查 NVIDIA 驱动和 Microsoft Visual C++ x64 运行库。缺少运行库时，启动器会下载并验证微软官方安装程序，按弹窗提示安装即可。如果系统要求重启，重启后再双击 Luna.cmd。本机全新安装时，首次语音预热用时约两分钟。

1. 准备 Windows 10/11 x64、支持 CUDA 的 NVIDIA 显卡和较新的显卡驱动。建议预留 15 GB 空间，使用 8 GB 或更大显存的显卡。不同显卡的最低显存需求尚待实测。
2. 将上面的启动包解压到简短、可写的本地目录，例如 `D:\Luna`，双击 **Luna.cmd**。首次自动从 GitHub 下载约 5 GB 文件，逐包校验和解压。下载中断后重新双击即可继续。以后也用同一个文件启动。
3. 首次弹窗中填写你自己的 [DeepSeek API Key](https://platform.deepseek.com/api_keys)。以后可右键露娜 → DeepSeek 设置更换。

[Releases](https://github.com/airasuki/Luna-Desktop/releases) 里的其他 ZIP 由启动器自动处理。GitHub 的 Source code 是开发用源码。程序自带 Python、Qt、PyTorch、语音模型和记忆检索模型，在 Windows 本机运行，无需另装 WSL。

## 和露娜相处

你以朝日的身份和露娜相处。关系从疏远、普通、熟悉、亲近到爱慕逐渐变化，确认交往后可以选择恋人或主仆模式。右键打开「关系设置」调整。公开版使用与桌面自用版相同的七套提示词。

右键 → 露娜设置 → 记忆库 → 新增记忆，可以添加、编辑和删除。自动记忆默认开启，通过 DeepSeek 后台提取并校验原话证据，更新自动资料，保护手动资料。否定、玩笑等歧义消息会保守跳过，仍可能漏记或误记。你也可以在聊天记录里手动摘录。关闭窗口后，如需手动停止服务，双击 Stop-Services.cmd。

### 每天的简短日记

右键 → 露娜设置 → 露娜日记。默认开启，有保存的聊天时会自动生成简短的当天话题和关键原话，保留否定与更正，不补写动作。关闭前未完成的后台任务下次启动继续处理。

### 两种下载方式

- 自动安装：下载页面上方的 Luna-Windows.zip，解压后双击 Luna.cmd。
- 手动准备：下载同一个启动包，再按 packages.json 中的 url 下载全部八个 ZIP，放入 Luna 目录下的 downloads 文件夹，保留原文件名。双击 Luna.cmd 会校验并解压本地文件。运行库和语音模型沿用 v3.5.0，pet.zip 必须使用 v3.9.0。


| 手动下载文件 | 大小 |
|---|---|
| [base0.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/base0.zip) | 422 MB |
| [cuda0.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda0.zip) | 661 MB |
| [cuda1.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda1.zip) | 1089 MB |
| [cuda2.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda2.zip) | 976 MB |
| [cuda3.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda3.zip) | 115 MB |
| [pet.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.9.0/pet.zip) | 84.9 MB |
| [torch0.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/torch0.zip) | 51 MB |
| [voice0.zip](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/voice0.zip) | 1343 MB |

已有用户请使用上方更新工具。个人记忆和日记保存在 private，升级前可以自行备份该文件夹。

## 数据和费用

文字对话、后台记忆整理和好感度评估使用 DeepSeek API，按你自己的账户计费。发送的内容包括本轮消息、角色提示、近期上下文及召回的记忆。语音由本机 GPT-SoVITS 生成。密钥经 Windows DPAPI 加密，保存在当前用户的 `%LOCALAPPDATA%\LunaSama\desktop.dpapi`。聊天和记忆保存在安装目录的 `private`，语音缓存位于 `out_repl`。请勿分享用过的安装目录。

## 致谢

最真挚地感谢 **[annali07 / luna-sama](https://github.com/annali07/luna-sama)**。从能拖动、换装、变换表情的 Qt 桌宠，到用一句参考语音让露娜开口说日语，本作沿用了原项目的客户端基础、立绘和表情配置、语音推理代码、参考音频以及作者发布的 [露娜语音权重](https://huggingface.co/nanax14/luna-sama)。原作者为整理台词、处理声音和训练模型付出的时间，让我们能从一个已经会说话的露娜开始。谢谢你把这些工作分享出来。

特别感谢知乎用户 **小仓朝日** 上传的角色卡。我们反复参考了卡里露娜对朝日的称呼、主仆之间的相处方式、她捉弄人的分寸和亲近后表达关心的方式，再把这些细节写进不同关系阶段的提示词。尤其感谢你留下那些细小的互动，让我们在调整回答时有了具体的参照。

感谢 [GPT-SoVITS](https://github.com/RVC-Boss/GPT-SoVITS)、[预训练模型提供者](https://huggingface.co/lj1995/GPT-SoVITS)、[多语言 E5](https://huggingface.co/intfloat/multilingual-e5-small)、Qt 和 PyTorch 社区。第三方组件和素材的权利归各自权利人所有。本作为非官方同人项目。

## 开发者

`fast/desktop` 为 Qt 客户端，`fast/cloud_chat.py` 负责对话，`fast/personas` 保存 V1.0，fast/personas_v11 保存 V1.1，V1.2 在 V1.1 上追加 fast/cloud_chat.py 的 STYLE_12，`fast/fast_voice.py` 和 `fast/voice_graph.py` 负责语音。运行服务仅监听本机 8000 和 9880 端口。使用 build-fast.ps1 -QtRoot 指向 Qt 6 MinGW 开发目录，需准备 g++、windres、.NET Framework 编译器和 Windows WinMetadata。发布包清单及 SHA-256 见 packages.json。
