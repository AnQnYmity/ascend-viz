# AscendC Hardware Studio

TypeScript 前端; Qt6/C++ 本地 HTTP 后端。

## 结构

- frontend/src：TypeScript 内存格子 UI，构建到 frontend/dist；
- backend/src：Qt 模型、验证器和 AscendC 代码生成器；
- backend/src/StudioServer.cpp：本地 HTTP API 和静态文件服务；
- 启动Hardware_Studio.bat：启动 WSL 后端并打开 Windows 浏览器。

## 运行

构建后端和前端：

    cd backend
    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/usr/lib/x86_64-linux-gnu/cmake
    cmake --build build

    cd ../frontend
    ../运行脚本安装前端依赖后执行 pnpm build

然后双击 启动Hardware_Studio.bat，或执行：

    ./run_backend.sh

浏览器打开 http://127.0.0.1:17860。

## API

- GET /api/state
- POST /api/action
- POST /api/validate
- POST /api/generate
- GET /api/export
- POST /api/import

## 注

- 一条开发者的文件路径硬编码在前端代码中。