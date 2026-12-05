# 推送到 GitHub（网络恢复后照做）

本地仓库已经就绪：`main` 分支、1 个提交（`753558c`）、工作区干净。

## 路线 A：有代理（推荐，能走真实登录窗口）

```bash
# 1) 让 gh / git 走代理（端口改成你自己的，Clash 常见 7890，V2Ray 常见 10809）
export HTTPS_PROXY=http://127.0.0.1:7890
export HTTP_PROXY=http://127.0.0.1:7890

# 2) 登录（会弹出浏览器登录页）
gh auth login -h github.com -p https --web

# 3) 建仓库并推送（默认私有；要公开改成 --public）
gh repo create esp32-wordcard --private --source . --remote origin --push
```

## 路线 B：用 PAT（不需要 git 传输，走 api.github.com）

在能访问 GitHub 的设备上生成 token：
**Settings → Developer settings → Personal access tokens → Fine-grained tokens**
权限选：`Contents: Read and write`、`Administration: Read and write`（创建仓库需要）。

```bash
export GH_TOKEN=github_pat_xxxxxxxx
gh repo create esp32-wordcard --private --source . --remote origin --push
```

如果 `gh` 仍然卡在 github.com（token 方式也会先访问 API，一般没问题），
可以直接调 Git Data API 上传（本地已有完整 git 对象，也可以让脚本逐个 blob 提交）。

## 路线 C：只加远端，手动推

```bash
git remote add origin https://github.com/<你的用户名>/esp32-wordcard.git
git push -u origin main
```

## 推送前记住两件事

1. **字体授权**：`src/font_data.cpp` 是用 Windows 的黑体 + Arial 生成的，公开仓库前建议换成开源字体
   重新生成：
   ```bash
   python tools/build_font.py \
     --cjk-font 字体/NotoSansCJK-Regular.ttc \
     --latin-font 字体/DejaVuSans.ttf
   git add -A && git commit -m "chore: 用开源字体重新生成字库"
   ```
2. 词库/音标来源的署名已在 `NOTICE.md`，别删。

## 网络自检

```bash
# github.com:443 能握手 = 可以正常 push
python -c "import socket,ssl;ssl.create_default_context().wrap_socket(socket.create_connection(('github.com',443),timeout=8),server_hostname='github.com')"
```
