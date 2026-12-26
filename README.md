# 露娜桌宠 · Luna Desktop

**[下载 Windows 完整版启动包](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/Luna-Windows.zip)**　·　[查看版本与校验值](https://github.com/airasuki/Luna-Desktop/releases/tag/v3.5.0)

用中文和露娜聊天，听她说日语，看中文字幕。按住 Alt 拖动她，用 Alt 加滚轮调整大小，右键换装、管理记忆或查看你们的关系。

## 第一次见面

首次启动会检查 NVIDIA 驱动和 Microsoft Visual C++ x64 运行库。缺少运行库时，启动器会下载并验证微软官方安装程序，按弹窗提示安装即可。如果系统要求重启，重启后再双击 Luna.cmd。本机全新安装时，首次语音预热用时约两分钟。

1. 准备 Windows 10/11 x64、支持 CUDA 的 NVIDIA 显卡和较新的显卡驱动。建议预留 15 GB 空间，使用 8 GB 或更大显存的显卡。不同显卡的最低显存需求尚待实测。
2. 将上面的启动包解压到简短、可写的本地目录，例如 `D:\Luna`，双击 **Luna.cmd**。首次自动从 GitHub 下载约 5 GB 文件，逐包校验和解压。下载中断后重新双击即可继续。以后也用同一个文件启动。
3. 首次弹窗中填写你自己的 [DeepSeek API Key](https://platform.deepseek.com/api_keys)。以后可右键露娜 → DeepSeek 设置更换。

## 手动下载资源

如果启动器自动下载速度较慢，也可以先用浏览器、下载器或其他支持断点续传的工具手动下载下面的资源。以下链接对应当前启动器使用的 **v3.5.0** 资源：

| 文件 | 大小（约） | 下载 |
|---|---:|---|
| `base0.zip` | 422 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/base0.zip) |
| `cuda0.zip` | 661 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda0.zip) |
| `cuda1.zip` | 1.06 GiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda1.zip) |
| `cuda2.zip` | 976 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda2.zip) |
| `cuda3.zip` | 115 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/cuda3.zip) |
| `pet.zip` | 85 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/pet.zip) |
| `torch0.zip` | 51 MiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/torch0.zip) |
| `voice0.zip` | 1.31 GiB | [直接下载](https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0/voice0.zip) |

手动下载后，**不要解压或重命名 ZIP 文件**，按以下步骤操作：

1. 在 `Luna.cmd` 所在目录中创建 `downloads` 文件夹（如果还没有）。
2. 将下载好的 ZIP 文件全部放入该文件夹，文件名保持与表格一致。
3. 双击 `Luna.cmd`。启动器会读取 `packages.json`，检查文件大小并逐个验证 SHA-256；验证通过后自动解压并继续安装。
4. 如果文件不完整或校验失败，启动器会提示错误并删除校验失败的文件。重新下载对应文件后再次运行即可。

可以只手动下载部分文件，剩余资源仍由启动器自动下载。手动下载和自动下载使用同一套文件清单及校验流程。

[Releases](https://github.com/airasuki/Luna-Desktop/releases) 里的其他 ZIP 由启动器自动处理。GitHub 的 Source code 是开发用源码。程序自带 Python、Qt、PyTorch、语音模型和记忆检索模型，在 Windows 本机运行，无需另装 WSL。

## 和露娜相处

你以朝日的身份和露娜相处。关系从疏远、普通、熟悉、亲近到爱慕逐渐变化，确认交往后可以选择恋人或主仆模式。右键打开「关系设置」调整。公开版使用与桌面自用版相同的七套提示词。

右键 → 露娜设置 → 记忆库 → 新增记忆，可以添加、编辑和删除。自动记忆默认开启，从新消息里识别偏好和部分经历。你也可以在聊天记录里手动摘录。关闭窗口后，如需手动停止服务，双击 Stop-Services.cmd。

## 数据和费用

文字对话和好感度评估使用 DeepSeek API，按你自己的账户计费。发送的内容包括本轮消息、角色提示、近期上下文及召回的记忆。语音由本机 GPT-SoVITS 生成。密钥经 Windows DPAPI 加密，保存在当前用户的 `%LOCALAPPDATA%\LunaSama\desktop.dpapi`。聊天和记忆保存在安装目录的 `private`，语音缓存位于 `out_repl`。请勿分享用过的安装目录。

## 致谢

最真挚地感谢 **[annali07 / luna-sama](https://github.com/annali07/luna-sama)**。从能拖动、换装、变换表情的 Qt 桌宠，到用一句参考语音让露娜开口说日语，本作沿用了原项目的客户端基础、立绘和表情配置、语音推理代码、参考音频以及作者发布的 [露娜语音权重](https://huggingface.co/nanax14/luna-sama)。原作者为整理台词、处理声音和训练模型付出的时间，让我们能从一个已经会说话的露娜开始。谢谢你把这些工作分享出来。

特别感谢知乎用户 **小仓朝日** 上传的角色卡。我们反复参考了卡里露娜对朝日的称呼、主仆之间的相处方式、她捉弄人的分寸和亲近后表达关心的方式，再把这些细节写进不同关系阶段的提示词。尤其感谢你留下那些细小的互动，让我们在调整回答时有了具体的参照。

感谢 [GPT-SoVITS](https://github.com/RVC-Boss/GPT-SoVITS)、[预训练模型提供者](https://huggingface.co/lj1995/GPT-SoVITS)、[多语言 E5](https://huggingface.co/intfloat/multilingual-e5-small)、Qt 和 PyTorch 社区。第三方组件和素材的权利归各自权利人所有。本作为非官方同人项目。

## 开发者

`fast/desktop` 为 Qt 客户端，`fast/cloud_chat.py` 负责对话，`fast/personas` 保存七份人格提示，`fast/fast_voice.py` 和 `fast/voice_graph.py` 负责语音。运行服务仅监听本机 8000 和 9880 端口。构建客户端可参照 build-fast.ps1，需准备 Qt 6 MinGW 开发环境。发布包清单及 SHA-256 见 packages.json。
