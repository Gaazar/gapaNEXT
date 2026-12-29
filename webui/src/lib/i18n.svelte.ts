const I18N: Record<string, Record<string, string>> = {
  zh: {
    display: '显示器', all_displays: '全部显示器', curve_editor: '曲线编辑器', link: '联动',
    reset: '重置', presets: '预设', preset_name_ph: '预设名称', save_preset: '保存预设',
    apply_gamma: '应用伽马', reset_linear: '重置线性', gamma_preview: '伽马预览',
    upload_image: '上传图片', reset_image: '重置图片', original: '原始', gamma: '伽马',
    builtin_test: '内置测试图', ready: '就绪', loading: '加载中...',
    no_presets: '没有找到预设', point_info_hint: '点击控制点查看数值 | 双击曲线添加 | 右键控制点删除',
    enter_preset_name: '请输入预设名称', invalid_preset: '无效的预设', save_failed: '保存失败',
    loaded: '已加载', applied: '已应用到显示器', failed: '失败',
    reset_ok: '已重置为线性伽马', all: '全部', error: '错误',
    channel: '通道', point: '点',
    keybindings: '快捷键', no_keybindings: '没有快捷键',
    foreground: '自动切换', foreground_enable: '按前台窗口自动切换伽马',
    foreground_hint: '切入目标窗口时应用预设，切出、最小化或关闭时恢复之前的伽马。关闭网页后仍然有效。',
    pick_window: '从已打开的窗口中选择', refresh: '刷新', process_name: '进程名', title_contains: '窗口标题包含',
    target_hint: '进程名和标题至少填一项，两项都填时需同时匹配。如果窗口标题常变，可只保留固定部分或留空。',
    foreground_error: '无法读取自动切换设置，请在本机通过 localhost 打开面板。',
    windows_error: '无法获取窗口列表，请手动填写。', foreground_saved: '已保存并启用自动切换',
    foreground_off: '已保存，自动切换已关闭', unavailable: '不可用',
    apply_preset: '应用预设', reset_display: '重置显示器', reset_all: '重置全部',
    press_combo: '按下组合键...', select_preset: '选择预设',
    update_preset: '更新预设',
    edit: '编辑', save: '保存', cancel: '取消', actions: '操作',
    action: '动作', details: '详情', hotkey: '快捷键',
    keybinding_admin_hint: '全屏游戏中快捷键无响应请尝试用管理员身份运行本程序',
    launch_starting: '正在启动服务…',
    launch_click_open: '请在对话框中点击"打开"',
    launch_failed: '连接失败。gapaNEXT 是否在运行？',
    launch_retry: '重试',
    update_available: '发现新版本',
    update_download: '下载',
  },
  en: {
    display: 'Display', all_displays: 'All Displays', curve_editor: 'Curve Editor', link: 'Link',
    reset: 'Reset', presets: 'Presets', preset_name_ph: 'preset_name', save_preset: 'Save as Preset',
    apply_gamma: 'Apply Gamma', reset_linear: 'Reset Linear', gamma_preview: 'Gamma Preview',
    upload_image: 'Upload Image', reset_image: 'Reset Image', original: 'Original', gamma: 'Gamma',
    builtin_test: 'Built-in test image', ready: 'Ready', loading: 'Loading...',
    no_presets: 'No presets found', point_info_hint: 'Click a control point to see values | Double-click canvas to add | Right-click point to delete',
    enter_preset_name: 'Enter a preset name', invalid_preset: 'Invalid preset', save_failed: 'Save failed',
    loaded: 'Loaded', applied: 'Applied to display', failed: 'Failed',
    reset_ok: 'Reset to linear gamma', all: 'ALL', error: 'Error',
    channel: 'Channel', point: 'Point',
    keybindings: 'Keybindings', no_keybindings: 'No keybindings',
    foreground: 'Auto Switch', foreground_enable: 'Switch gamma by foreground window',
    foreground_hint: 'Apply a preset while the target window is active. Switching away, minimizing or closing it restores the previous gamma. The browser can be closed.',
    pick_window: 'Choose an open window', refresh: 'Refresh', process_name: 'Process name', title_contains: 'Window title contains',
    target_hint: 'Enter at least one field. If both are set, both must match. For changing titles, keep only the stable part or leave the title blank.',
    foreground_error: 'Could not load the rule. Open the panel on this computer via localhost.',
    windows_error: 'Could not list windows. Enter the target manually.', foreground_saved: 'Saved. Auto switch is on.',
    foreground_off: 'Saved. Auto switch is off.', unavailable: 'Unavailable',
    apply_preset: 'Apply Preset', reset_display: 'Reset Display', reset_all: 'Reset All',
    press_combo: 'press combo...', select_preset: 'select preset',
    update_preset: 'Update Preset',
    edit: 'Edit', save: 'Save', cancel: 'Cancel', actions: 'Actions',
    action: 'Action', details: 'Details', hotkey: 'Hotkey',
    keybinding_admin_hint: 'If hotkeys don\'t respond in fullscreen games, try running the program as administrator.',
    launch_starting: 'Starting server…',
    launch_click_open: 'Click “Open” in the dialog',
    launch_failed: 'Failed to connect. Is gapaNEXT running?',
    launch_retry: 'Retry',
    update_available: 'Update available',
    update_download: 'Download',
  },
};

function getInitialLang(): 'zh' | 'en' {
  if (typeof navigator !== 'undefined' && (navigator.language || '').startsWith('zh')) {
    return 'zh';
  }
  return 'en';
}

const lang = $state({ current: getInitialLang() as 'zh' | 'en' });

export function t(key: string): string {
  return I18N[lang.current]?.[key] || key;
}

export function toggleLang() {
  lang.current = lang.current === 'zh' ? 'en' : 'zh';
}

export function isZh(): boolean {
  return lang.current === 'zh';
}
