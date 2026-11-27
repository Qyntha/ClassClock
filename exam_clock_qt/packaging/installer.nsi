; 考试时钟 · NSIS 安装脚本
;
; 编译：makensis packaging\installer.nsi
; 产物：dist\考试时钟_Setup_<version>.exe
;
; 功能：
;   1. 按当前用户安装到 %LOCALAPPDATA%\Programs\ExamClock（不需要管理员）
;   2. 检测到旧版本时，在「安装选项」页让用户选择：卸载旧版后安装 / 共存安装
;   3. 同一页勾选：桌面快捷方式 / 开始菜单 / 固定到任务栏
;   4. 重装不覆盖已有的 exams.json；卸载默认保留考试安排

Unicode true

!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

; 版本号：直接读 version.txt（与程序、exe 资源同一个来源）
!define /file APP_VERSION "..\version.txt"
!searchparse "${APP_VERSION}" "" APP_VERSION_MAJOR "." APP_VERSION_MINOR "." APP_VERSION_PATCH
!define /math APP_VERSION_PATCH_NUM ${APP_VERSION_PATCH} + 0

!define APP_NAME        "考试时钟"
!define APP_EXE         "exam_clock_qt.exe"
!define APP_PUBLISHER   "相思通讯社"
!define UNINST_KEY_BASE "Software\Microsoft\Windows\CurrentVersion\Uninstall"

Var OLD_FOUND
Var OLD_UNINST
Var OLD_DIR
Var OLD_DESC
Var OLD_EXAMS_BACKUP
Var REMOVE_OLD
Var WANT_DESKTOP
Var WANT_START
Var WANT_TASKBAR
Var UNINST_KEY
Var SHORTCUT_NAME
Var hChkDesktop
Var hChkStart
Var hChkTaskbar
Var hRadioRemove
Var hRadioCoexist

Name "${APP_NAME}"
OutFile "..\dist\考试时钟_Setup_${APP_VERSION}.exe"
InstallDir "$LOCALAPPDATA\Programs\ExamClock"
InstallDirRegKey HKCU "Software\ExamClock" "InstallDir"
RequestExecutionLevel user
SetCompressor lzma

Icon "app.ico"
UninstallIcon "app.ico"

VIProductVersion "${APP_VERSION_MAJOR}.${APP_VERSION_MINOR}.${APP_VERSION_PATCH_NUM}.0"
VIAddVersionKey "ProductName"     "${APP_NAME}"
VIAddVersionKey "FileDescription" "${APP_NAME} 安装程序"
VIAddVersionKey "CompanyName"     "${APP_PUBLISHER}"
VIAddVersionKey "FileVersion"     "${APP_VERSION}"
VIAddVersionKey "ProductVersion"  "${APP_VERSION}"
VIAddVersionKey "LegalCopyright"  "© 2026 ${APP_PUBLISHER}"

!define MUI_ABORTWARNING
!define MUI_ICON "app.ico"
!define MUI_UNICON "app.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "立即启动考试时钟"

!insertmacro MUI_PAGE_WELCOME
Page custom OptionsPageShow OptionsPageLeave
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "SimpChinese"

; ---------------------------------------------------------------------------
; 公用小函数
; ---------------------------------------------------------------------------
Function SetCoexistPaths
    StrCpy $INSTDIR "$LOCALAPPDATA\Programs\ExamClock-${APP_VERSION}"
    StrCpy $UNINST_KEY "${UNINST_KEY_BASE}\ExamClock-${APP_VERSION}"
    StrCpy $SHORTCUT_NAME "${APP_NAME} ${APP_VERSION}"
FunctionEnd

; ---------------------------------------------------------------------------
; 初始化：检测旧版本（静默安装时默认共存，绝不擅自卸载别人的版本）
; ---------------------------------------------------------------------------
Function .onInit
    StrCpy $OLD_FOUND "0"
    StrCpy $OLD_UNINST ""
    StrCpy $OLD_DIR ""
    StrCpy $OLD_DESC ""
    StrCpy $OLD_EXAMS_BACKUP "0"
    StrCpy $REMOVE_OLD "0"
    StrCpy $WANT_DESKTOP "1"
    StrCpy $WANT_START "1"
    StrCpy $WANT_TASKBAR "0"
    StrCpy $UNINST_KEY "${UNINST_KEY_BASE}\ExamClock"
    StrCpy $SHORTCUT_NAME "${APP_NAME}"

    ; 1) 我们自己装的版本（注册表里的安装位置）
    ReadRegStr $0 HKCU "${UNINST_KEY_BASE}\ExamClock" "InstallLocation"
    ${If} $0 != ""
    ${AndIf} ${FileExists} "$0\uninstall.exe"
        StrCpy $OLD_UNINST '"$0\uninstall.exe"'
        StrCpy $OLD_DIR "$0"
        StrCpy $OLD_DESC "$0"
        StrCpy $OLD_FOUND "1"
        Goto detectDone
    ${EndIf}

    ; 2) 默认目录里还有卸载器（注册表被清掉的情况）
    ${If} ${FileExists} "$LOCALAPPDATA\Programs\ExamClock\uninstall.exe"
        StrCpy $OLD_UNINST '"$LOCALAPPDATA\Programs\ExamClock\uninstall.exe"'
        StrCpy $OLD_DIR "$LOCALAPPDATA\Programs\ExamClock"
        StrCpy $OLD_DESC "$LOCALAPPDATA\Programs\ExamClock"
        StrCpy $OLD_FOUND "1"
        Goto detectDone
    ${EndIf}

    ; 3) 更早的系统级版本（HKLM 里登记为「考试时钟 1.0」）
    ;    NSIS 是 32 位程序，HKLM\Software 会自动重定向到 WOW6432Node
    ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\考试时钟" "UninstallString"
    ${If} $0 != ""
        StrCpy $OLD_UNINST $0
        StrCpy $OLD_DESC "早期版本（考试时钟 1.0，系统级安装）"
        StrCpy $OLD_FOUND "1"
    ${EndIf}

  detectDone:
    ; 静默安装：检测到旧版就共存，不弹任何窗口
    ${If} ${Silent}
    ${AndIf} $OLD_FOUND == "1"
        Call SetCoexistPaths
    ${EndIf}
FunctionEnd

; ---------------------------------------------------------------------------
; 「安装选项」页：旧版本处理 + 快捷方式
; ---------------------------------------------------------------------------
Function OptionsPageShow
    !insertmacro MUI_HEADER_TEXT "安装选项" "选择旧版本的处理方式和要创建的快捷方式"

    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}

    ${NSD_CreateLabel} 0 0 100% 22u "安装完成后要创建哪些快捷方式："
    Pop $0

    ${NSD_CreateCheckbox} 8u 20u 100% 12u "创建桌面快捷方式"
    Pop $hChkDesktop
    ${NSD_Check} $hChkDesktop

    ${NSD_CreateCheckbox} 8u 36u 100% 12u "添加到开始菜单"
    Pop $hChkStart
    ${NSD_Check} $hChkStart

    ${NSD_CreateCheckbox} 8u 52u 100% 12u "固定到任务栏（Windows 11 可能需要手动确认）"
    Pop $hChkTaskbar

    ${If} $OLD_FOUND == "1"
        ${NSD_CreateGroupBox} 0 70u 100% 68u "检测到已安装的旧版本"
        Pop $0

        ${NSD_CreateLabel} 10u 84u 100% 12u "$OLD_DESC"
        Pop $0

        ${NSD_CreateRadioButton} 10u 102u 100% 12u "卸载旧版本后安装（推荐，考试安排会保留）"
        Pop $hRadioRemove
        ${NSD_Check} $hRadioRemove

        ${NSD_CreateRadioButton} 10u 118u 100% 12u "保留旧版本，共存安装到单独目录"
        Pop $hRadioCoexist
    ${EndIf}

    nsDialogs::Show
FunctionEnd

Function OptionsPageLeave
    ; ---- 快捷方式 ----
    StrCpy $WANT_DESKTOP "0"
    ${NSD_GetState} $hChkDesktop $0
    ${If} $0 == ${BST_CHECKED}
        StrCpy $WANT_DESKTOP "1"
    ${EndIf}

    StrCpy $WANT_START "0"
    ${NSD_GetState} $hChkStart $0
    ${If} $0 == ${BST_CHECKED}
        StrCpy $WANT_START "1"
    ${EndIf}

    StrCpy $WANT_TASKBAR "0"
    ${NSD_GetState} $hChkTaskbar $0
    ${If} $0 == ${BST_CHECKED}
        StrCpy $WANT_TASKBAR "1"
    ${EndIf}

    ; ---- 旧版本 ----
    ${If} $OLD_FOUND == "1"
        ${NSD_GetState} $hRadioCoexist $0
        ${If} $0 == ${BST_CHECKED}
            Call SetCoexistPaths
        ${Else}
            ; 只记下意图：真正卸载要等用户点「安装」之后再做，
            ; 否则用户在目录页返回/取消时，旧版本已经没了。
            StrCpy $REMOVE_OLD "1"
        ${EndIf}
    ${EndIf}
FunctionEnd

; ---------------------------------------------------------------------------
; 安装
; ---------------------------------------------------------------------------
Section "安装考试时钟" SecInstall
    ; 用户已经确认安装，这时候才卸载旧版本（考试安排先备份）
    ${If} $REMOVE_OLD == "1"
        ${If} $OLD_DIR != ""
        ${AndIf} ${FileExists} "$OLD_DIR\exams.json"
            CopyFiles /SILENT "$OLD_DIR\exams.json" "$TEMP\ec_old_exams.json"
            StrCpy $OLD_EXAMS_BACKUP "1"
        ${EndIf}
        ExecWait '$OLD_UNINST /S'
    ${EndIf}

    SetOutPath "$INSTDIR"

    ; 升级 / 重装不覆盖已有的考试安排
    StrCpy $R1 "0"
    ${If} ${FileExists} "$INSTDIR\exams.json"
        CopyFiles /SILENT "$INSTDIR\exams.json" "$TEMP\ec_exams_keep.json"
        StrCpy $R1 "1"
    ${EndIf}

    ; 程序本体 + Qt 运行库 + 示例 exams.json + Sounds 铃声目录
    File /r "app\*.*"

    ${If} $R1 == "1"
        CopyFiles /SILENT "$TEMP\ec_exams_keep.json" "$INSTDIR\exams.json"
        Delete "$TEMP\ec_exams_keep.json"
    ${EndIf}

    ; 从被卸载的旧版本里带过来的考试安排（跨目录升级）
    ${If} $OLD_EXAMS_BACKUP == "1"
        CopyFiles /SILENT "$TEMP\ec_old_exams.json" "$INSTDIR\exams.json"
        Delete "$TEMP\ec_old_exams.json"
        StrCpy $OLD_EXAMS_BACKUP "0"
    ${EndIf}

    WriteUninstaller "$INSTDIR\uninstall.exe"

    ; 卸载时要用的信息（共存安装的键名、快捷方式名都不一样）
    WriteINIStr "$INSTDIR\install_info.ini" "info" "shortcut" "$SHORTCUT_NAME"
    WriteINIStr "$INSTDIR\install_info.ini" "info" "uninstkey" "$UNINST_KEY"

    ; ---- 快捷方式 ----
    ${If} $WANT_START == "1"
        CreateDirectory "$SMPROGRAMS\$SHORTCUT_NAME"
        CreateShortcut "$SMPROGRAMS\$SHORTCUT_NAME\$SHORTCUT_NAME.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
        CreateShortcut "$SMPROGRAMS\$SHORTCUT_NAME\卸载${APP_NAME}.lnk" "$INSTDIR\uninstall.exe"
    ${EndIf}

    ${If} $WANT_DESKTOP == "1"
        CreateShortcut "$DESKTOP\$SHORTCUT_NAME.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    ${EndIf}

    ; ---- 固定到任务栏（尽力而为）----
    ${If} $WANT_TASKBAR == "1"
        FileOpen $9 "$TEMP\ec_pin.ps1" w
        FileWrite $9 "$$s = New-Object -ComObject Shell.Application$\r$\n"
        FileWrite $9 "$$s.ShellExecute('$INSTDIR\${APP_EXE}', '', '$INSTDIR', 'taskbarpin', 0)$\r$\n"
        FileClose $9
        ExecWait 'powershell -NoProfile -ExecutionPolicy Bypass -File "$TEMP\ec_pin.ps1"'
        Delete "$TEMP\ec_pin.ps1"
        Sleep 1500

        ; 兜底：把快捷方式直接放进任务栏固定目录（部分系统需重启资源管理器）
        ${IfNot} ${FileExists} "$APPDATA\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\$SHORTCUT_NAME.lnk"
            CreateShortcut "$TEMP\ec_pin.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
            CopyFiles /SILENT "$TEMP\ec_pin.lnk" "$APPDATA\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\$SHORTCUT_NAME.lnk"
            Delete "$TEMP\ec_pin.lnk"
            Sleep 800
        ${EndIf}

        ${IfNot} ${FileExists} "$APPDATA\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\$SHORTCUT_NAME.lnk"
            MessageBox MB_ICONINFORMATION \
                "Windows 没有允许自动固定到任务栏。$\r$\n请手动固定：右键桌面或开始菜单里的「$SHORTCUT_NAME」→ 更多 → 固定到任务栏。"
        ${EndIf}
    ${EndIf}

    ; ---- 控制面板「程序和功能」信息 ----
    WriteRegStr HKCU "$UNINST_KEY" "DisplayName"     "$SHORTCUT_NAME"
    WriteRegStr HKCU "$UNINST_KEY" "DisplayVersion"  "${APP_VERSION}"
    WriteRegStr HKCU "$UNINST_KEY" "Publisher"       "${APP_PUBLISHER}"
    WriteRegStr HKCU "$UNINST_KEY" "DisplayIcon"     "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "$UNINST_KEY" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "$UNINST_KEY" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "$UNINST_KEY" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKCU "$UNINST_KEY" "NoModify" 1
    WriteRegDWORD HKCU "$UNINST_KEY" "NoRepair" 1

    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntFmt $0 "0x%08X" $0
    WriteRegDWORD HKCU "$UNINST_KEY" "EstimatedSize" "$0"
SectionEnd

; ---------------------------------------------------------------------------
; 卸载
; ---------------------------------------------------------------------------
Section "Uninstall"
    ; 读回安装时记录的快捷方式名和卸载键（共存安装各用各的）
    StrCpy $R0 "${APP_NAME}"
    StrCpy $R9 "${UNINST_KEY_BASE}\ExamClock"
    ${If} ${FileExists} "$INSTDIR\install_info.ini"
        ReadINIStr $R0 "$INSTDIR\install_info.ini" "info" "shortcut"
        ReadINIStr $R9 "$INSTDIR\install_info.ini" "info" "uninstkey"
    ${EndIf}

    ; 考试安排是用户数据：默认保留，除非用户选择一起删除
    StrCpy $R2 "0"
    ${If} ${FileExists} "$INSTDIR\exams.json"
        StrCpy $R2 "1"
        ${IfNot} ${Silent}
            MessageBox MB_YESNO|MB_ICONQUESTION \
                "是否保留 exams.json（你的考试安排数据）？$\r$\n$\r$\n选「是」：保留文件，以后重装可直接继续用。$\r$\n选「否」：连考试安排一起删除。" \
                IDYES examsDecided
            StrCpy $R2 "0"
        ${EndIf}
    ${EndIf}
  examsDecided:

    InitPluginsDir
    ${If} $R2 == "1"
        CopyFiles /SILENT "$INSTDIR\exams.json" "$PLUGINSDIR\exams_backup.json"
    ${EndIf}

    ; 快捷方式 / 任务栏固定
    Delete "$DESKTOP\$R0.lnk"
    Delete "$SMPROGRAMS\$R0\$R0.lnk"
    Delete "$SMPROGRAMS\$R0\卸载${APP_NAME}.lnk"
    RMDir "$SMPROGRAMS\$R0"
    Delete "$APPDATA\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\$R0.lnk"

    Delete "$INSTDIR\uninstall.exe"
    RMDir /r "$INSTDIR"

    ${If} $R2 == "1"
        CreateDirectory "$INSTDIR"
        CopyFiles /SILENT "$PLUGINSDIR\exams_backup.json" "$INSTDIR\exams.json"
    ${EndIf}

    DeleteRegKey HKCU "$R9"
    DeleteRegKey HKCU "Software\ExamClock"
SectionEnd
