@echo off
setlocal

REM %~dp0 = 脚本所在目录（含末尾反斜杠），确保无论从哪里双击都能正确定位
set ROOT=%~dp0
set CERTS_DIR=%ROOT%certs
set CLIENT_CERTS=%ROOT%socketclient\certs

REM -- 优先使用 PATH 中的 openssl（Git / Anaconda 自带），其次找 Qt 自带路径
set OPENSSL=openssl
where openssl >nul 2>&1
if errorlevel 1 (
    set OPENSSL=C:\Qt\Tools\OpenSSLv3\Win_x64\bin\openssl.exe
)

echo ============================================================
echo  Chatroom 证书生成脚本
echo  输出目录: %CERTS_DIR%
echo  使用 OpenSSL: %OPENSSL%
echo ============================================================

"%OPENSSL%" version
if errorlevel 1 (
    echo.
    echo [错误] 找不到 openssl.exe！
    echo 请安装 Git for Windows 或 Qt OpenSSL 工具后重试。
    pause & exit /b 1
)

REM -- 创建目录
if not exist "%CERTS_DIR%" mkdir "%CERTS_DIR%"
if not exist "%CLIENT_CERTS%" mkdir "%CLIENT_CERTS%"

cd /d "%CERTS_DIR%"

echo.
echo [1/5] 生成 CA 私钥 (ca.key)...
"%OPENSSL%" genrsa -out ca.key 2048
if errorlevel 1 ( echo [失败] & pause & exit /b 1 )

echo [2/5] 生成自签名 CA 证书 (ca.crt, 有效期10年)...
"%OPENSSL%" req -x509 -new -nodes -key ca.key -sha256 -days 3650 ^
    -out ca.crt -subj "/C=CN/O=Chatroom/CN=ChatroomCA"
if errorlevel 1 ( echo [失败] & pause & exit /b 1 )

echo [3/5] 生成服务端私钥 (server.key)...
"%OPENSSL%" genrsa -out server.key 2048
if errorlevel 1 ( echo [失败] & pause & exit /b 1 )

echo [4/5] 生成服务端 CSR...
"%OPENSSL%" req -new -key server.key -out server.csr ^
    -subj "/C=CN/O=Chatroom/CN=localhost"
if errorlevel 1 ( echo [失败] & pause & exit /b 1 )

REM -- 写 SAN 扩展（用 > 重定向逐行写入，避免 echo 末尾空格问题）
echo authorityKeyIdentifier=keyid,issuer> san.ext
echo basicConstraints=CA:FALSE>> san.ext
echo keyUsage = digitalSignature, nonRepudiation, keyEncipherment, dataEncipherment>> san.ext
echo subjectAltName = IP:127.0.0.1,DNS:localhost>> san.ext

echo [5/5] 用 CA 签署服务端证书（含 SAN）...
"%OPENSSL%" x509 -req -in server.csr -CA ca.crt -CAkey ca.key ^
    -CAcreateserial -out server.crt -days 3650 -sha256 -extfile san.ext
if errorlevel 1 ( echo [失败] & pause & exit /b 1 )

REM -- 把 ca.crt 复制到客户端资源目录
echo.
echo 复制 ca.crt 到客户端资源目录...
copy /Y ca.crt "%CLIENT_CERTS%\ca.crt" >nul

echo.
echo ============================================================
echo  [完成] 生成文件：
echo    %CERTS_DIR%\ca.crt       -- CA 证书
echo    %CERTS_DIR%\ca.key       -- CA 私钥（请勿泄露）
echo    %CERTS_DIR%\server.crt   -- 服务端证书
echo    %CERTS_DIR%\server.key   -- 服务端私钥（请勿泄露）
echo    %CLIENT_CERTS%\ca.crt    -- 已复制，供客户端编译嵌入
echo.
echo  下一步：
echo    将 server.crt 和 server.key 复制到服务端 exe 目录
echo    （或直接运行服务端，它会自动在 certs\ 目录找到证书）
echo ============================================================
pause
