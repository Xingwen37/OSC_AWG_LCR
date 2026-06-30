本工程的目标是实现一个集成示波器、信号发生器、LCR电桥功能的多功能仪器的GUI设计
像素尺寸：800x480
当前进度：
示波器：底部测量参数显示栏、测量参数选择浮窗
信号发生器：底部波形参数显示栏、发生波形选择浮窗
LCR电桥：底部测量参数显示栏、主测量面板
待完成：右侧导航栏
示波器：主设置栏
信号发生器：主设置栏
LCR电桥：主设置栏

工程结构树
//2026.1.4
Project_Root/
├── User_UI/
│   ├── ui_app.c
│   ├── ui_app.h
│   ├── models/
│   │   ├── model_xx.c
│   │   ├── model_xx.h
│   │   ├── model_settings.c
│   │   └── model_settings.h
│   ├── views/
│   │   ├── view_xx.c
│   │   ├── view_xx.h
│   │   ├── view_settings.c
│   │   └── view_settings.h
│   ├── presenters/
│   │   ├── presenter_xx.c
│   │   ├── presenter_xx.h
│   │   ├── presenter_global.c
│   │   └── presenter_global.h
│   ├── common/
│   │   ├── ui_conf.h
│   │   ├── ui_helpers.c
│   │   ├── ui_helpers.h
│   │   ├── ui_xx_helpers.c
│   │   ├── ui_xx_helpers.h
│   │   ├── ui_yy_helpers.c
│   │   └── ui_yy_helpers.h
│   └── assets/
│       ├── fonts/
│       └── images/
└── main.c
