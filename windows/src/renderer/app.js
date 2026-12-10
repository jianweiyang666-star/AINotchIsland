'use strict';

(function () {
  const api = window.islandAPI;
  const stageRootEl = document.getElementById('stage-root');
  const shellEl = document.getElementById('island-shell');
  const compactBarEl = document.getElementById('compact-bar');
  const expandedContentEl = document.getElementById('expanded-content');
  const compactPetBtn = document.getElementById('compact-pet-btn');
  const compactCanvas = document.getElementById('compact-canvas');
  const heroCanvas = document.getElementById('hero-canvas');
  const excursionCanvas = document.getElementById('excursion-canvas');
  const heroAvatarBtn = document.getElementById('hero-avatar-btn');
  const heroHeadlineEl = document.getElementById('hero-headline');
  const heroSubtitleEl = document.getElementById('hero-subtitle');
  const brandDotEl = document.getElementById('brand-dot');
  const brandThemeTagEl = document.getElementById('brand-theme-tag');
  const collapseBtn = document.getElementById('collapse-btn');
  const heroMarkAllBtn = document.getElementById('hero-mark-all-btn');
  const themeStripEl = document.getElementById('theme-strip');
  const filterRowEl = document.getElementById('filter-row');
  const taskViewportEl = document.getElementById('task-viewport');
  const platformBackdropEl = document.getElementById('platform-backdrop');
  const platformPopoverEl = document.getElementById('platform-popover');
  const dockBackdropEl = document.getElementById('dock-backdrop');
  const dockPopoverEl = document.getElementById('dock-popover');
  const usageStripEl = document.getElementById('usage-strip');
  const usageStripIconEl = document.getElementById('usage-strip-icon');
  const usageStripTotalEl = document.getElementById('usage-strip-total');
  const usageMiniBarEl = document.getElementById('usage-mini-bar');
  const usageMiniLegendEl = document.getElementById('usage-mini-legend');
  const usageStripTagEl = document.getElementById('usage-strip-tag');
  const usageStripCaretEl = document.getElementById('usage-strip-caret');
  const usageBackdropEl = document.getElementById('usage-backdrop');
  const usagePopoverEl = document.getElementById('usage-popover');
  const pushBackdropEl = document.getElementById('push-backdrop');
  const pushPopoverEl = document.getElementById('push-popover');
  const hookBtn = document.getElementById('hook-btn');
  const hookDot = document.getElementById('hook-dot');
  const hookLabel = document.getElementById('hook-label');
  const autoreadBtn = document.getElementById('autoread-btn');
  const autoreadDot = document.getElementById('autoread-dot');
  const pushBtn = document.getElementById('push-btn');
  const dockBtn = document.getElementById('dock-btn');
  const hoverBtn = document.getElementById('hover-btn');
  const refreshBtn = document.getElementById('refresh-btn');
  const trafficDots = Array.from(document.querySelectorAll('.traffic-dot'));

  let state = {
    tasks: [],
    selectedFilter: 'all',
    isDrawerOpen: false,
    isIslandVisible: true,
    isClaudeHookInstalled: false,
    previewMoodOverride: null,
    pokeNonce: 0,
    jumpedTaskKey: null,
    theme: 'minimalCat',
    dockMode: 'topEdge',
    topAnchorRatio: 0.5,
    sideAnchorRatio: 0.32,
    activeDockPreset: 'topCenter',
    hoverToExpand: false,
    autoReadGreen: true,
    hideOnFullscreen: true,
    soundAlerts: false,
    globalShortcutEnabled: true,
    isAnimationPaused: false,
    isOnBattery: false,
    displayRefreshHz: 60,
    disabledApps: [],
    dailyTokenBudget: 0,
    remotePush: {
      enabled: false,
      channel: 'bark',
      endpointURL: '',
      secret: '',
      channelConfigs: {},
      notifyRed: true,
      notifyGreen: true,
      onlyWhenIdle: false,
      idleThresholdSeconds: 60,
      pendingDelaySeconds: 0,
      minDurationForGreenSeconds: 0,
    },
    pushChannels: [
      { id: 'bark', displayName: 'Bark', shortName: 'Bark', isLiveActivity: false, urlPlaceholder: 'https://api.day.app/你的Key/', supportsSecret: false, hint: 'iPhone / Apple Watch 推荐：安装免费开源 Bark App，复制 GET 推送链接粘贴即可' },
      { id: 'dingtalk', displayName: '钉钉机器人', shortName: '钉钉', isLiveActivity: false, urlPlaceholder: 'https://oapi.dingtalk.com/robot/send?access_token=...', supportsSecret: true, hint: '全品牌手机/手表通用：电脑端钉钉群设置 → 机器人 → 自定义（关键词填「灵动岛」或大写「AI」）' },
      { id: 'feishu', displayName: '飞书机器人', shortName: '飞书', isLiveActivity: false, urlPlaceholder: 'https://open.feishu.cn/open-apis/bot/v2/hook/...', supportsSecret: true, hint: '全品牌手机/手表通用：建飞书群 → 添加自定义机器人 → 复制 Webhook 地址' },
      { id: 'wecom', displayName: '企业微信', shortName: '企微', isLiveActivity: false, urlPlaceholder: 'https://qyapi.weixin.qq.com/cgi-bin/webhook/send?key=...', supportsSecret: false, hint: '微信/全品牌手表通用：企业微信群 → 添加群机器人 → 复制 Webhook 地址' },
      { id: 'activitysmith', displayName: 'ActivitySmith 岛', shortName: 'iPhone岛', isLiveActivity: true, urlPlaceholder: '粘贴 ActivitySmith API Key (ask_...)', supportsSecret: false, hint: 'iPhone 顶部真·灵动岛同步：粘贴 Dashboard 的 API Key（ask_...），电脑红黄绿数字实时上岛' },
      { id: 'pushward', displayName: 'PushWard 岛', shortName: 'PushWard', isLiveActivity: true, urlPlaceholder: '粘贴 PushWard Integration Key (hlk_...)', supportsSecret: false, hint: 'iPhone 顶部真·灵动岛同步（永久免费 250 次/月）：粘贴 PushWard 的 Integration Key（hlk_...）' },
      { id: 'ntfy', displayName: 'ntfy', shortName: 'ntfy', isLiveActivity: false, urlPlaceholder: 'https://ntfy.sh/你的专属主题名', supportsSecret: false, hint: '安卓/iOS 免注册通用：手机装 ntfy App 订阅同一个主题名即可接收震动通知' },
      { id: 'webhook', displayName: 'Webhook', shortName: 'Webhook', isLiveActivity: false, urlPlaceholder: 'https://your-server.com/webhook', supportsSecret: false, hint: '通用 JSON POST：将任务状态、应用名、标题与时间戳推送到你的自定义接口' },
    ],
    usageSnapshot: {
      updatedAtMs: 0,
      todayTotalTokens: 0,
      todayInputTokens: 0,
      todayOutputTokens: 0,
      todayCacheTokens: 0,
      todayEstimatedCostUSD: 0,
      byApp: [],
      contextByTaskKey: {},
      highContextTaskCount: 0,
      codexRateLimits: null,
    },
    supportedApps: [
      { id: 'antigravity', label: 'Gemini (AGY)', shortTag: 'Gemini', color: '#4285f4' },
      { id: 'codex', label: 'Codex (GPT)', shortTag: 'Codex', color: '#10a37f' },
      { id: 'claude', label: 'Claude Code', shortTag: 'Claude', color: '#d97757' },
      { id: 'workbuddy', label: 'WorkBuddy', shortTag: 'WorkBuddy', color: '#00a4ff' },
      { id: 'cursor', label: 'Cursor', shortTag: 'Cursor', color: '#e2e8f0' },
      { id: 'qwenwork', label: '千问办公', shortTag: '千问办公', color: '#615ced' },
      { id: 'opencode', label: 'OpenCode', shortTag: 'OpenCode', color: '#eab308' },
      { id: 'cline', label: 'Cline / Roo', shortTag: 'Cline/Roo', color: '#f43f8e' },
    ],
  };

  // Single source of truth for each AI platform's official company brand colors & mini vector logo marks
  const APP_BRAND_STYLES = {
    antigravity: {
      primary: '#4285f4',
      text: '#6ca8ff',
      bar: 'linear-gradient(90deg, #4285f4 0%, #34a853 42%, #fbbc04 74%, #ea4335 100%)',
    },
    codex: {
      primary: '#10a37f',
      text: '#26dc9f',
      bar: 'linear-gradient(90deg, #10a37f 0%, #22d39e 100%)',
    },
    claude: {
      primary: '#d97757',
      text: '#f49774',
      bar: 'linear-gradient(90deg, #d97757 0%, #f2926f 100%)',
    },
    workbuddy: {
      primary: '#00a4ff',
      text: '#48ceff',
      bar: 'linear-gradient(90deg, #0095ff 0%, #34ccff 100%)',
    },
    cursor: {
      primary: '#e2e8f0',
      text: '#f1f5f9',
      bar: 'linear-gradient(90deg, #bfcbd9 0%, #f8fafc 100%)',
    },
    qwenwork: {
      primary: '#615ced',
      text: '#a198ff',
      bar: 'linear-gradient(90deg, #615ced 0%, #9685ff 100%)',
    },
    opencode: {
      primary: '#eab308',
      text: '#fcd34d',
      bar: 'linear-gradient(90deg, #eab308 0%, #fde047 100%)',
    },
    cline: {
      primary: '#f43f8e',
      text: '#ff7ab8',
      bar: 'linear-gradient(90deg, #ec4899 0%, #fb71b5 100%)',
    },
  };

  let brandSvgSeq = 0;

  function getAppBrandStyle(appId) {
    return APP_BRAND_STYLES[appId] || {
      primary: '#4285f4',
      text: '#6ca8ff',
      bar: 'linear-gradient(90deg, #4285f4 0%, #6ca8ff 100%)',
    };
  }

  function brandLogoSvg(appId, size = 12, muted = false) {
    brandSvgSeq += 1;
    const gid = `bg${brandSvgSeq}`;
    const op = muted ? '0.34' : '1';
    const common = `class="brand-logo-svg" width="${size}" height="${size}" viewBox="0 0 16 16" style="opacity:${op}" aria-hidden="true"`;
    switch (appId) {
      case 'antigravity':
        return `<svg ${common}><defs><linearGradient id="${gid}" x1="12%" y1="78%" x2="88%" y2="22%"><stop offset="0%" stop-color="#4285f4"/><stop offset="40%" stop-color="#34a853"/><stop offset="72%" stop-color="#fbbc04"/><stop offset="100%" stop-color="#ea4335"/></linearGradient></defs><path d="M8 0.8 Q9.15 6.85 15.2 8 Q9.15 9.15 8 15.2 Q6.85 9.15 0.8 8 Q6.85 6.85 8 0.8 Z" fill="url(#${gid})"/></svg>`;
      case 'codex': {
        const petals = [0, 60, 120, 180, 240, 300]
          .map((deg) => `<path d="M-1.3 -1.9 L2.1 -1.9 A2.55 2.55 0 1 0 0.8 -6.6 L-1.3 -1.9" transform="rotate(${deg})"/>`)
          .join('');
        return `<svg ${common}><g transform="translate(8 8)" fill="none" stroke="#1fd198" stroke-width="1.32" stroke-linecap="round" stroke-linejoin="round">${petals}</g></svg>`;
      }
      case 'claude': {
        let rays = '';
        for (let i = 0; i < 8; i += 1) {
          const ang = (i * Math.PI) / 4 + Math.PI / 8;
          const r2 = i % 2 === 0 ? 7.2 : 6.0;
          const x1 = (8 + Math.cos(ang) * 2.0).toFixed(2);
          const y1 = (8 + Math.sin(ang) * 2.0).toFixed(2);
          const x2 = (8 + Math.cos(ang) * r2).toFixed(2);
          const y2 = (8 + Math.sin(ang) * r2).toFixed(2);
          rays += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}"/>`;
        }
        return `<svg ${common}><g stroke="#ee8a66" stroke-width="1.85" stroke-linecap="round">${rays}</g><circle cx="8" cy="8" r="2.1" fill="#ee8a66"/></svg>`;
      }
      case 'qwenwork':
        return `<svg ${common}><defs><linearGradient id="${gid}" x1="0%" y1="0%" x2="100%" y2="100%"><stop offset="0%" stop-color="#6860fa"/><stop offset="100%" stop-color="#a594ff"/></linearGradient></defs><polygon points="8,0.8 9.9,6.1 15.2,8 9.9,9.9 8,15.2 6.1,9.9 0.8,8 6.1,6.1" fill="url(#${gid})"/><circle cx="8" cy="8" r="2.0" fill="rgba(255,255,255,0.92)"/></svg>`;
      case 'workbuddy':
        return `<svg ${common}><defs><linearGradient id="${gid}" x1="0%" y1="0%" x2="100%" y2="100%"><stop offset="0%" stop-color="#0095ff"/><stop offset="100%" stop-color="#38d0ff"/></linearGradient></defs><path d="M2.2 5.2 L3.0 1.2 L6.1 3.8 L9.9 3.8 L13.0 1.2 L13.8 5.2 A3.2 3.2 0 0 1 14.7 7.5 L14.7 10.7 A3.3 3.3 0 0 1 11.4 14 L4.6 14 A3.3 3.3 0 0 1 1.3 10.7 L1.3 7.5 A3.2 3.2 0 0 1 2.2 5.2 Z" fill="url(#${gid})"/><rect x="4.5" y="7.1" width="2.1" height="3.8" rx="1.05" fill="#fff"/><rect x="9.4" y="7.1" width="2.1" height="3.8" rx="1.05" fill="#fff"/></svg>`;
      case 'cursor':
        return `<svg ${common}><polygon points="8,1.0 14.1,4.5 8,8.0 1.9,4.5" fill="#f8fafc"/><polygon points="8,8.0 14.1,4.5 14.1,11.5 8,15.0" fill="#cbd5e1"/><polygon points="8,8.0 1.9,4.5 1.9,11.5 8,15.0" fill="#768499"/></svg>`;
      case 'opencode':
        return `<svg ${common}><rect x="1.4" y="2.2" width="13.2" height="11.6" rx="2.7" fill="rgba(250,204,21,0.18)" stroke="#facc15" stroke-width="1.45"/><path d="M4.6 5.9 L7.4 8.0 L4.6 10.1 M8.6 10.1 L11.7 10.1" fill="none" stroke="#facc15" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>`;
      case 'cline':
        return `<svg ${common}><line x1="8" y1="1.3" x2="8" y2="4.2" stroke="#f759a0" stroke-width="1.5" stroke-linecap="round"/><rect x="1.5" y="4.0" width="13.0" height="10.0" rx="3.4" fill="#f43f8e"/><circle cx="5.4" cy="9.0" r="1.5" fill="#fff"/><circle cx="10.6" cy="9.0" r="1.5" fill="#fff"/></svg>`;
      default:
        return `<span class="pop-dot" style="background:${getAppBrandStyle(appId).primary};opacity:${op}"></span>`;
    }
  }

  let isPinnedOpen = false;
  let isPlatformPickerOpen = false;
  let isDockPickerOpen = false;
  let isUsagePopoverOpen = false;
  let isPushSettingsOpen = false;
  let draftPushConfig = null;
  let pushTestStatus = null; // { ok: boolean, message: string }
  let isSendingTestPush = false;
  let lastBudgetToastDayKey = null;
  let draftDisabledApps = new Set();
  let hoverOpenTimer = null;
  let hoverCloseTimer = null;
  let lastPokeTime = -100;
  let lastMoodCameoTime = -100;
  let lastDoneEnteredTime = -100;
  let lastArrivalTime = -100;
  let wasUrgentRecall = false;
  let prevMood = 'idle';
  let pokeToast = null;
  let pokeToastTimer = null;
  let rafId = null;
  let lastFrameMs = 0;
  let lastPopoverLockSent = false;
  let audioCtx = null;
  let didSeedAlertSounds = false;
  const seenAlertTaskStamps = new Map();

  function playAlertChime(kind) {
    try {
      const Ctx = window.AudioContext || window.webkitAudioContext;
      if (!Ctx) return;
      if (!audioCtx) audioCtx = new Ctx();
      if (audioCtx.state === 'suspended') {
        audioCtx.resume().catch(() => {});
      }
      const now = audioCtx.currentTime;
      const notes = kind === 'red'
        ? [{ freq: 587.33, start: 0, dur: 0.14 }, { freq: 880.0, start: 0.13, dur: 0.22 }]
        : [{ freq: 659.25, start: 0, dur: 0.11 }, { freq: 783.99, start: 0.10, dur: 0.12 }, { freq: 987.77, start: 0.20, dur: 0.24 }];

      for (const n of notes) {
        const osc = audioCtx.createOscillator();
        const gain = audioCtx.createGain();
        osc.type = 'sine';
        osc.frequency.setValueAtTime(n.freq, now + n.start);
        gain.gain.setValueAtTime(0.0001, now + n.start);
        gain.gain.exponentialRampToValueAtTime(kind === 'red' ? 0.11 : 0.08, now + n.start + 0.02);
        gain.gain.exponentialRampToValueAtTime(0.0001, now + n.start + n.dur);
        osc.connect(gain);
        gain.connect(audioCtx.destination);
        osc.start(now + n.start);
        osc.stop(now + n.start + n.dur + 0.02);
      }
    } catch {}
  }

  function cloneDraftPushConfig(src) {
    const base = src && typeof src === 'object' ? src : {};
    const channel = base.channel || 'bark';
    const map = {};
    if (base.channelConfigs && typeof base.channelConfigs === 'object') {
      for (const [k, v] of Object.entries(base.channelConfigs)) {
        if (v && typeof v === 'object') {
          map[k] = {
            endpointURL: String(v.endpointURL || ''),
            secret: String(v.secret || ''),
            enabled: v.enabled !== undefined ? Boolean(v.enabled) : Boolean(v.endpointURL),
          };
        }
      }
    }
    if (base.endpointURL && Object.keys(map).length === 0) {
      map[channel] = {
        endpointURL: String(base.endpointURL || ''),
        secret: String(base.secret || ''),
        enabled: true,
      };
    }
    const cur = map[channel] || { endpointURL: '', secret: '', enabled: false };
    return {
      enabled: Boolean(base.enabled),
      channel,
      endpointURL: cur.endpointURL,
      secret: cur.secret,
      channelConfigs: map,
      notifyRed: base.notifyRed !== undefined ? Boolean(base.notifyRed) : true,
      notifyGreen: base.notifyGreen !== undefined ? Boolean(base.notifyGreen) : true,
      onlyWhenIdle: Boolean(base.onlyWhenIdle),
      idleThresholdSeconds: Number(base.idleThresholdSeconds) || 60,
      pendingDelaySeconds: Math.max(0, Number(base.pendingDelaySeconds) || 0),
      minDurationForGreenSeconds: Math.max(0, Number(base.minDurationForGreenSeconds) || 0),
    };
  }

  function ensureDraftChannelEntry(draft, chId) {
    if (!draft.channelConfigs || typeof draft.channelConfigs !== 'object') {
      draft.channelConfigs = {};
    }
    if (!draft.channelConfigs[chId]) {
      draft.channelConfigs[chId] = { endpointURL: '', secret: '', enabled: false };
    }
    return draft.channelConfigs[chId];
  }

  function countActiveDraftChannels(draft) {
    const channels = getPushChannels();
    const active = [];
    for (const ch of channels) {
      const e = draft.channelConfigs && draft.channelConfigs[ch.id];
      if (e && e.enabled && String(e.endpointURL || '').trim()) {
        active.push(ch.shortName);
      }
    }
    return active;
  }

  // Drag tracking for floating / 4-edge live magnetic docking
  let dragCandidate = null;
  let didDragMove = false;
  let dragPreviewState = null;
  let snapSettleTimer = null;

  // Click-through hit testing: only capture mouse when inside .island-shell
  let lastInteractive = false;
  function updateHitTest(clientX, clientY) {
    if (dragCandidate) {
      if (!lastInteractive) {
        lastInteractive = true;
        api.setMouseInteractive(true);
      }
      return;
    }
    const r = shellEl.getBoundingClientRect();
    const pad = 12;
    const inside = clientX >= r.left - pad && clientX <= r.right + pad
      && clientY >= r.top - pad && clientY <= r.bottom + pad;
    if (inside !== lastInteractive) {
      lastInteractive = inside;
      api.setMouseInteractive(inside);
    }
  }

  function normalizedDockMode() {
    if (dragPreviewState && dragPreviewState.active && dragPreviewState.previewMode) {
      return dragPreviewState.previewMode;
    }
    const m = state.dockMode;
    if (m === 'topIsland' || m === 'topEdge') return 'topEdge';
    if (m === 'bottomEdge' || m === 'leftEdge' || m === 'rightEdge' || m === 'floating') return m;
    return 'topEdge';
  }

  function activeDockPresetId() {
    if (state.activeDockPreset) return state.activeDockPreset;
    const m = normalizedDockMode();
    if (m === 'leftEdge') return 'leftEdge';
    if (m === 'rightEdge') return 'rightEdge';
    if (m === 'floating') return 'floating';
    const r = typeof state.topAnchorRatio === 'number' ? state.topAnchorRatio : 0.5;
    if (m === 'bottomEdge') {
      if (r <= 0.25) return 'bottomLeft';
      if (r >= 0.75) return 'bottomRight';
      return 'bottomCenter';
    }
    if (r <= 0.25) return 'topLeft';
    if (r >= 0.75) return 'topRight';
    return 'topCenter';
  }

  const DOCK_PRESET_UI = [
    { id: 'topLeft', label: '顶左·横', glyph: '↖' },
    { id: 'topCenter', label: '顶中·横', glyph: '↑' },
    { id: 'topRight', label: '顶右·横', glyph: '↗' },
    { id: 'leftEdge', label: '左侧·竖', glyph: '⇤' },
    { id: 'floating', label: '自由悬浮', glyph: '✦' },
    { id: 'rightEdge', label: '右侧·竖', glyph: '⇥' },
    { id: 'bottomLeft', label: '底左·横', glyph: '↙' },
    { id: 'bottomCenter', label: '底中·横', glyph: '↓' },
    { id: 'bottomRight', label: '底右·横', glyph: '↘' },
  ];

  function isAtDockedScreenEdge(e) {
    if (!e) return false;
    const mode = normalizedDockMode();
    if (mode === 'topEdge') return e.clientY <= 2;
    if (mode === 'bottomEdge') return e.clientY >= (window.innerHeight - 3);
    if (mode === 'leftEdge') return e.clientX <= 2;
    if (mode === 'rightEdge') return e.clientX >= (window.innerWidth - 3);
    return false;
  }

  function finishDragIfNeeded() {
    if (!dragCandidate) return;
    const pointerId = dragCandidate.pointerId;
    if (didDragMove) {
      api.endDrag();
      shellEl.classList.remove('dragging');
      try {
        if (pointerId != null && shellEl.hasPointerCapture(pointerId)) {
          shellEl.releasePointerCapture(pointerId);
        }
      } catch {}
      setTimeout(() => { didDragMove = false; }, 120);
    }
    dragCandidate = null;
  }

  // Velocity-aware hover intent state (optional opt-in on Windows; default is click-to-open + press-to-drag)
  let lastPointerSample = null;
  let smoothedPointerSpeed = 0;
  let pendingFastSweepUpgrade = false;
  let lastCollapseAtMs = 0;

  function samplePointerSpeed(clientX, clientY) {
    const now = performance.now();
    if (lastPointerSample) {
      const dt = (now - lastPointerSample.t) / 1000;
      if (dt > 0.16) {
        smoothedPointerSpeed = 0;
      } else if (dt >= 0.002) {
        const dist = Math.hypot(clientX - lastPointerSample.x, clientY - lastPointerSample.y);
        const instant = dist / dt;
        smoothedPointerSpeed = instant * 0.65 + smoothedPointerSpeed * 0.35;
      }
    }
    lastPointerSample = { x: clientX, y: clientY, t: now };
    return smoothedPointerSpeed;
  }

  function scheduleHoverOpen(delayMs) {
    clearTimeout(hoverOpenTimer);
    hoverOpenTimer = setTimeout(() => {
      hoverOpenTimer = null;
      pendingFastSweepUpgrade = false;
      if (state.hoverToExpand && !state.isDrawerOpen && !dragCandidate && !didDragMove) {
        shellEl.classList.remove('hover-wake');
        isPinnedOpen = false;
        api.setDrawerOpen(true);
      }
    }, delayMs);
  }

  window.addEventListener('mousemove', (e) => {
    const speed = samplePointerSpeed(e.clientX, e.clientY);
    updateHitTest(e.clientX, e.clientY);
    if (state.hoverToExpand && pendingFastSweepUpgrade && hoverOpenTimer && !state.isDrawerOpen && !dragCandidate && !didDragMove) {
      if (isAtDockedScreenEdge(e) || speed < 190) {
        pendingFastSweepUpgrade = false;
        scheduleHoverOpen(220);
      }
    }
  });

  compactBarEl.addEventListener('dragstart', (e) => {
    e.preventDefault();
  });

  shellEl.addEventListener('pointerdown', (e) => {
    if (!state.isDrawerOpen && e.button === 0) {
      clearTimeout(hoverOpenTimer);
      hoverOpenTimer = null;
      pendingFastSweepUpgrade = false;
      shellEl.classList.remove('hover-wake');
      lastInteractive = true;
      api.setMouseInteractive(true);
      dragCandidate = {
        pointerId: e.pointerId,
        startScreenX: e.screenX,
        startScreenY: e.screenY,
      };
      didDragMove = false;
    }
  });

  window.addEventListener('pointermove', (e) => {
    if (!dragCandidate || dragCandidate.pointerId !== e.pointerId) return;
    if (didDragMove && e.buttons === 0) {
      finishDragIfNeeded();
      return;
    }
    const dx = e.screenX - dragCandidate.startScreenX;
    const dy = e.screenY - dragCandidate.startScreenY;
    if (!didDragMove && Math.hypot(dx, dy) > 4) {
      didDragMove = true;
      clearTimeout(hoverOpenTimer);
      hoverOpenTimer = null;
      shellEl.classList.add('dragging');
      try {
        shellEl.setPointerCapture(e.pointerId);
      } catch {}
      api.startDrag(dragCandidate.startScreenX, dragCandidate.startScreenY);
    }
    if (didDragMove) {
      api.moveDrag(e.screenX, e.screenY);
    }
  });

  window.addEventListener('pointerup', (e) => {
    if (dragCandidate && dragCandidate.pointerId === e.pointerId) {
      finishDragIfNeeded();
    }
  });

  window.addEventListener('pointercancel', (e) => {
    if (dragCandidate && dragCandidate.pointerId === e.pointerId) {
      finishDragIfNeeded();
    }
  });

  window.addEventListener('mouseup', () => {
    if (dragCandidate) {
      finishDragIfNeeded();
    }
  });

  window.addEventListener('blur', () => {
    if (dragCandidate) {
      finishDragIfNeeded();
    }
  });

  shellEl.addEventListener('mouseenter', (e) => {
    clearTimeout(hoverCloseTimer);
    hoverCloseTimer = null;
    if (!lastInteractive) {
      lastInteractive = true;
      api.setMouseInteractive(true);
    }
    if (state.hoverToExpand && !state.isDrawerOpen && !dragCandidate && !didDragMove) {
      // Subtle visual magnetic wake cue + calm 280ms dwell so press-and-drag is never interrupted
      shellEl.classList.add('hover-wake');
      if (isAtDockedScreenEdge(e) || smoothedPointerSpeed < 260) {
        pendingFastSweepUpgrade = false;
        scheduleHoverOpen(280);
      } else {
        pendingFastSweepUpgrade = true;
        scheduleHoverOpen(340);
      }
    }
  });

  shellEl.addEventListener('mouseleave', () => {
    clearTimeout(hoverOpenTimer);
    hoverOpenTimer = null;
    pendingFastSweepUpgrade = false;
    shellEl.classList.remove('hover-wake');
    if (state.isDrawerOpen && !isPinnedOpen && !isPlatformPickerOpen && !isDockPickerOpen && !isUsagePopoverOpen && !isPushSettingsOpen) {
      clearTimeout(hoverCloseTimer);
      hoverCloseTimer = setTimeout(() => {
        hoverCloseTimer = null;
        if (state.isDrawerOpen && !isPinnedOpen && !isPlatformPickerOpen && !isDockPickerOpen && !isUsagePopoverOpen && !isPushSettingsOpen) {
          lastCollapseAtMs = Date.now();
          api.setDrawerOpen(false);
        }
      }, 220);
    }
  });

  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      if (isPushSettingsOpen) {
        isPushSettingsOpen = false;
        renderUI();
        return;
      }
      if (isUsagePopoverOpen) {
        isUsagePopoverOpen = false;
        renderUI();
        return;
      }
      if (isDockPickerOpen) {
        isDockPickerOpen = false;
        renderUI();
        return;
      }
      if (isPlatformPickerOpen) {
        isPlatformPickerOpen = false;
        renderUI();
        return;
      }
      if (state.isDrawerOpen) {
        isPinnedOpen = false;
        api.setDrawerOpen(false);
      }
    }
  });

  function formatRelativeTime(ms) {
    if (!ms) return '';
    const diff = Math.max(0, Math.floor((Date.now() - ms) / 1000));
    if (diff < 45) return '刚刚';
    if (diff < 3600) return `${Math.floor(diff / 60)}分钟前`;
    if (diff < 86400) return `${Math.floor(diff / 3600)}小时前`;
    return `${Math.floor(diff / 86400)}天前`;
  }

  function getCounts() {
    let red = 0;
    let yellow = 0;
    let green = 0;
    for (const t of state.tasks) {
      if (t.state === 'red') red += 1;
      else if (t.state === 'yellow') yellow += 1;
      else if (t.state === 'green') green += 1;
    }
    return { red, yellow, green };
  }

  function getActiveMood() {
    if (state.previewMoodOverride) return state.previewMoodOverride;
    const { red, yellow, green } = getCounts();
    return window.resolveIslandMood(red, yellow, green);
  }

  function getFilteredTasks() {
    if (state.selectedFilter === 'all') return state.tasks;
    return state.tasks.filter((t) => t.state === state.selectedFilter);
  }

  function showToast(text, duration = 2200) {
    pokeToast = text;
    clearTimeout(pokeToastTimer);
    pokeToastTimer = setTimeout(() => {
      pokeToast = null;
      renderUI();
    }, duration);
    renderUI();
  }

  function renderThemeStrip() {
    themeStripEl.innerHTML = '';
    const prefix = document.createElement('span');
    prefix.className = 'theme-strip-label';
    prefix.title = '仅切换上方桌宠皮肤外观，不筛选下方消息列表';
    prefix.innerHTML = '<span class="theme-strip-icon">🎨</span><span>皮肤</span>';
    themeStripEl.appendChild(prefix);

    const sep = document.createElement('span');
    sep.className = 'theme-strip-divider';
    themeStripEl.appendChild(sep);

    for (const id of window.THEME_ORDER) {
      const th = window.ISLAND_THEMES[id];
      const btn = document.createElement('button');
      btn.className = `theme-chip${state.theme === id ? ' active' : ''}`;
      btn.title = th.skinTooltip || th.menuTitle;
      btn.innerHTML = `<img class="theme-chip-avatar" src="../../assets/sprites/${th.avatarFile}" alt="" /><span>${th.displayName}</span>`;
      btn.addEventListener('click', () => {
        isPinnedOpen = true;
        api.selectTheme(id);
      });
      themeStripEl.appendChild(btn);
    }
  }

  function getSupportedApps() {
    return Array.isArray(state.supportedApps) && state.supportedApps.length > 0
      ? state.supportedApps
      : [
          { id: 'antigravity', label: 'Gemini (AGY)', shortTag: 'Gemini', color: '#4285f4' },
          { id: 'codex', label: 'Codex (GPT)', shortTag: 'Codex', color: '#10a37f' },
          { id: 'claude', label: 'Claude Code', shortTag: 'Claude', color: '#d97757' },
          { id: 'workbuddy', label: 'WorkBuddy', shortTag: 'WorkBuddy', color: '#00a4ff' },
          { id: 'cursor', label: 'Cursor', shortTag: 'Cursor', color: '#e2e8f0' },
          { id: 'qwenwork', label: '千问办公', shortTag: '千问办公', color: '#615ced' },
          { id: 'opencode', label: 'OpenCode', shortTag: 'OpenCode', color: '#eab308' },
          { id: 'cline', label: 'Cline / Roo', shortTag: 'Cline/Roo', color: '#f43f8e' },
        ];
  }

  function getDisabledSet() {
    return new Set(Array.isArray(state.disabledApps) ? state.disabledApps : []);
  }

  function getPlatformSummary() {
    const apps = getSupportedApps();
    const disabled = getDisabledSet();
    const enabledCount = apps.filter((a) => !disabled.has(a.id)).length;
    if (enabledCount >= apps.length) return { isAll: true, enabledCount, total: apps.length, label: '全量' };
    if (enabledCount === 0) return { isAll: false, enabledCount: 0, total: apps.length, label: '未选' };
    return { isAll: false, enabledCount, total: apps.length, label: `${enabledCount}/${apps.length}` };
  }

  function setsEqual(a, b) {
    if (a.size !== b.size) return false;
    for (const v of a) {
      if (!b.has(v)) return false;
    }
    return true;
  }

  function formatTokens(count) {
    const n = Math.max(0, Math.round(Number(count) || 0));
    if (n >= 1_000_000_000) return `${(n / 1_000_000_000).toFixed(2)}B`;
    if (n >= 1_000_000) {
      const v = n / 1_000_000;
      return v >= 100 ? `${Math.round(v)}M` : (v >= 10 ? `${v.toFixed(1)}M` : `${v.toFixed(2)}M`);
    }
    if (n >= 1_000) {
      const v = n / 1_000;
      return v >= 100 ? `${Math.round(v)}K` : `${v.toFixed(1)}K`;
    }
    return String(n);
  }

  function getUsageSnapshot() {
    return state.usageSnapshot || {
      todayTotalTokens: 0,
      todayInputTokens: 0,
      todayOutputTokens: 0,
      todayCacheTokens: 0,
      todayEstimatedCostUSD: 0,
      byApp: [],
      contextByTaskKey: {},
      highContextTaskCount: 0,
      codexRateLimits: null,
    };
  }

  function syncPickerOpenHeight() {
    const anyPickerOpen = state.isDrawerOpen && (isPlatformPickerOpen || isDockPickerOpen || isUsagePopoverOpen);
    const anyModal = state.isDrawerOpen && (isPlatformPickerOpen || isDockPickerOpen || isUsagePopoverOpen || isPushSettingsOpen);
    expandedContentEl.classList.toggle('picker-open', anyPickerOpen);
    expandedContentEl.classList.toggle('push-open', state.isDrawerOpen && isPushSettingsOpen);
    if (anyModal !== lastPopoverLockSent) {
      lastPopoverLockSent = anyModal;
      if (api.setPopoverOpen) api.setPopoverOpen(anyModal);
    }
  }

  function getPushChannels() {
    return Array.isArray(state.pushChannels) && state.pushChannels.length > 0 ? state.pushChannels : [];
  }

  function renderPushPopover() {
    syncPickerOpenHeight();
    const show = isPushSettingsOpen && state.isDrawerOpen;
    if (!show) {
      pushBackdropEl.classList.add('hidden');
      pushPopoverEl.innerHTML = '';
      return;
    }
    pushBackdropEl.classList.remove('hidden');
    if (!draftPushConfig) {
      draftPushConfig = cloneDraftPushConfig(state.remotePush);
    }
    const channels = getPushChannels();
    const activeCh = channels.find((c) => c.id === draftPushConfig.channel) || channels[0];
    const activeEntry = activeCh ? ensureDraftChannelEntry(draftPushConfig, activeCh.id) : { endpointURL: '', secret: '', enabled: true };
    draftPushConfig.endpointURL = activeEntry.endpointURL;
    draftPushConfig.secret = activeEntry.secret;

    pushPopoverEl.innerHTML = '';

    // Header
    const header = document.createElement('div');
    header.className = 'push-pop-header';
    const title = document.createElement('span');
    title.className = 'push-pop-title';
    title.textContent = '📱 手机 / 手表推送联动';
    header.appendChild(title);

    const headRight = document.createElement('div');
    headRight.className = 'push-pop-head-right';
    const enablePill = document.createElement('button');
    enablePill.className = `push-enable-pill${draftPushConfig.enabled ? ' on' : ''}`;
    enablePill.textContent = draftPushConfig.enabled ? '已开启' : '未开启';
    enablePill.addEventListener('click', (e) => {
      e.stopPropagation();
      draftPushConfig.enabled = !draftPushConfig.enabled;
      renderPushPopover();
    });
    headRight.appendChild(enablePill);

    const closeBtn = document.createElement('button');
    closeBtn.className = 'pop-close-btn';
    closeBtn.textContent = '✕';
    closeBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPushSettingsOpen = false;
      renderUI();
    });
    headRight.appendChild(closeBtn);
    header.appendChild(headRight);
    pushPopoverEl.appendChild(header);

    const div1 = document.createElement('div');
    div1.className = 'platform-pop-divider';
    pushPopoverEl.appendChild(div1);

    // 6-channel grid (each channel remembers its own URL/secret + shows green dot when enabled)
    const grid = document.createElement('div');
    grid.className = 'push-channel-grid';
    for (const ch of channels) {
      const chCfg = draftPushConfig.channelConfigs && draftPushConfig.channelConfigs[ch.id];
      const chReady = Boolean(chCfg && chCfg.enabled && String(chCfg.endpointURL || '').trim());
      const btn = document.createElement('button');
      btn.className = `push-ch-btn${draftPushConfig.channel === ch.id ? ' active' : ''}${chReady ? ' configured' : ''}`;
      btn.innerHTML = `${chReady ? '<span class="push-ch-dot"></span>' : ''}<span>${ch.displayName}</span>`;
      btn.addEventListener('click', (e) => {
        e.stopPropagation();
        draftPushConfig.channel = ch.id;
        const nextEntry = ensureDraftChannelEntry(draftPushConfig, ch.id);
        draftPushConfig.endpointURL = nextEntry.endpointURL;
        draftPushConfig.secret = nextEntry.secret;
        pushTestStatus = null;
        renderPushPopover();
      });
      grid.appendChild(btn);
    }
    pushPopoverEl.appendChild(grid);

    // URL input + Paste button
    const urlRow = document.createElement('div');
    urlRow.className = 'push-input-row';
    const urlInput = document.createElement('input');
    urlInput.type = 'text';
    urlInput.className = 'push-input';
    urlInput.placeholder = activeCh ? activeCh.urlPlaceholder : 'https://...';
    urlInput.value = activeEntry.endpointURL || '';
    urlInput.addEventListener('input', (e) => {
      const val = e.target.value;
      const hadURL = Boolean(String(activeEntry.endpointURL || '').trim());
      const hasURL = Boolean(val.trim());
      activeEntry.endpointURL = val;
      if (!hadURL && hasURL) {
        activeEntry.enabled = true;
      }
      draftPushConfig.endpointURL = val;
      if (hadURL !== hasURL) {
        const selStart = urlInput.selectionStart;
        const selEnd = urlInput.selectionEnd;
        renderPushPopover();
        const nextInput = pushPopoverEl.querySelector('.push-input');
        if (nextInput) {
          nextInput.focus();
          try { nextInput.setSelectionRange(selStart, selEnd); } catch {}
        }
      }
    });
    urlRow.appendChild(urlInput);

    const pasteBtn = document.createElement('button');
    pasteBtn.className = 'push-paste-btn';
    pasteBtn.textContent = '粘贴';
    pasteBtn.addEventListener('click', async (e) => {
      e.stopPropagation();
      let text = '';
      if (api.readClipboardText) {
        text = await api.readClipboardText();
      }
      if (text) {
        activeEntry.endpointURL = text;
        activeEntry.enabled = true;
        draftPushConfig.endpointURL = text;
        urlInput.value = text;
        renderPushPopover();
      }
    });
    urlRow.appendChild(pasteBtn);
    pushPopoverEl.appendChild(urlRow);

    // Optional secret input for DingTalk / Feishu
    if (activeCh && activeCh.supportsSecret) {
      const secInput = document.createElement('input');
      secInput.type = 'text';
      secInput.className = 'push-input';
      secInput.placeholder = '选填：加签密钥（如钉钉 SEC... 或飞书签名密钥）';
      secInput.value = activeEntry.secret || '';
      secInput.addEventListener('input', (e) => {
        activeEntry.secret = e.target.value;
        draftPushConfig.secret = e.target.value;
      });
      pushPopoverEl.appendChild(secInput);
    }

    // Per-channel simultaneous push toggle + active channel summary
    const subRow = document.createElement('div');
    subRow.className = 'push-ch-subrow';
    const chToggle = document.createElement('button');
    const chOn = Boolean(activeEntry.enabled);
    const chHasURL = Boolean(String(activeEntry.endpointURL || '').trim());
    chToggle.className = `push-check-chip${chOn && chHasURL ? ' checked' : ''}`;
    chToggle.textContent = chOn
      ? (chHasURL ? `☑ 已开启 ${activeCh ? activeCh.shortName : '此渠道'} 推送` : `☑ 待填 ${activeCh ? activeCh.shortName : ''} 地址`)
      : `☐ 已关闭 ${activeCh ? activeCh.shortName : '此渠道'} 推送`;
    chToggle.addEventListener('click', (e) => {
      e.stopPropagation();
      activeEntry.enabled = !activeEntry.enabled;
      renderPushPopover();
    });
    subRow.appendChild(chToggle);

    const activeNames = countActiveDraftChannels(draftPushConfig);
    const sum = document.createElement('span');
    sum.className = 'push-ch-active-summary';
    if (activeNames.length > 0) {
      sum.textContent = activeNames.length > 1
        ? `同时推：${activeNames.join(' + ')}`
        : `当前开启：${activeNames[0]}`;
    } else {
      sum.textContent = '暂无开启渠道';
      sum.style.color = '#ffb86c';
    }
    subRow.appendChild(sum);
    pushPopoverEl.appendChild(subRow);

    // Trigger toggles
    const triggers = document.createElement('div');
    triggers.className = 'push-triggers';
    const addToggle = (label, key) => {
      const btn = document.createElement('button');
      const on = Boolean(draftPushConfig[key]);
      btn.className = `push-check-chip${on ? ' checked' : ''}`;
      btn.textContent = `${on ? '☑' : '☐'} ${label}`;
      btn.addEventListener('click', (e) => {
        e.stopPropagation();
        draftPushConfig[key] = !draftPushConfig[key];
        renderPushPopover();
      });
      triggers.appendChild(btn);
    };
    addToggle('🔴 审批提醒', 'notifyRed');
    addToggle('🟢 完成提醒', 'notifyGreen');
    addToggle('离开 1 分钟才推', 'onlyWhenIdle');
    pushPopoverEl.appendChild(triggers);

    // 5-minute anti-spam preset rows (unhandled delay + long-task completion filter)
    const presetRows = document.createElement('div');
    presetRows.className = 'push-preset-rows';
    const addPresetRow = (label, key, presets) => {
      const row = document.createElement('div');
      row.className = 'push-preset-row';
      const lbl = document.createElement('span');
      lbl.className = 'push-preset-label';
      lbl.textContent = label;
      row.appendChild(lbl);

      const pillsWrap = document.createElement('div');
      pillsWrap.className = 'push-preset-pills';
      const curVal = Number(draftPushConfig[key]) || 0;
      for (const p of presets) {
        const b = document.createElement('button');
        b.className = `push-preset-pill${curVal === p.val ? ' active' : ''}`;
        b.textContent = p.label;
        b.addEventListener('click', (e) => {
          e.stopPropagation();
          draftPushConfig[key] = p.val;
          renderPushPopover();
        });
        pillsWrap.appendChild(b);
      }
      row.appendChild(pillsWrap);
      presetRows.appendChild(row);
    };
    addPresetRow('未处理延迟推', 'pendingDelaySeconds', [
      { val: 0, label: '立即' },
      { val: 60, label: '1分' },
      { val: 300, label: '5分' },
      { val: 600, label: '10分' },
    ]);
    addPresetRow('完成仅推长任务', 'minDurationForGreenSeconds', [
      { val: 0, label: '不限' },
      { val: 60, label: '>1分' },
      { val: 300, label: '>5分' },
      { val: 600, label: '>10分' },
    ]);
    pushPopoverEl.appendChild(presetRows);

    // Hint or test status
    const hint = document.createElement('div');
    if (pushTestStatus) {
      hint.className = `push-hint ${pushTestStatus.ok ? 'ok' : 'err'}`;
      hint.textContent = pushTestStatus.ok ? `✓ ${pushTestStatus.message}` : pushTestStatus.message;
    } else {
      hint.className = 'push-hint';
      hint.textContent = activeCh ? activeCh.hint : '';
    }
    pushPopoverEl.appendChild(hint);

    const div2 = document.createElement('div');
    div2.className = 'platform-pop-divider';
    pushPopoverEl.appendChild(div2);

    // Footer actions
    const footer = document.createElement('div');
    footer.className = 'push-footer';

    const leftActs = document.createElement('div');
    leftActs.className = 'platform-pop-actions';

    const testBtn = document.createElement('button');
    testBtn.className = 'push-test-btn';
    testBtn.disabled = isSendingTestPush;
    const isLiveCh = Boolean(activeCh && activeCh.isLiveActivity);
    testBtn.textContent = isSendingTestPush ? '发送中...' : (isLiveCh ? '同步测试' : '发送测试');
    testBtn.addEventListener('click', async (e) => {
      e.stopPropagation();
      if (!api.sendTestPush) return;
      isSendingTestPush = true;
      pushTestStatus = { ok: true, message: isLiveCh ? '正在同步到 iPhone 灵动岛...' : '正在发送测试...' };
      renderPushPopover();
      const res = await api.sendTestPush(draftPushConfig);
      isSendingTestPush = false;
      pushTestStatus = res || { ok: false, message: '发送失败' };
      renderPushPopover();
    });
    leftActs.appendChild(testBtn);

    if (isLiveCh && api.dismissLiveIsland) {
      const dismissBtn = document.createElement('button');
      dismissBtn.className = 'pop-cancel-btn';
      dismissBtn.disabled = isSendingTestPush;
      dismissBtn.textContent = '收起手机岛';
      dismissBtn.addEventListener('click', async (e) => {
        e.stopPropagation();
        isSendingTestPush = true;
        pushTestStatus = { ok: true, message: '正在收起手机灵动岛...' };
        renderPushPopover();
        const res = await api.dismissLiveIsland(draftPushConfig);
        isSendingTestPush = false;
        pushTestStatus = res || { ok: false, message: '收起失败' };
        renderPushPopover();
      });
      leftActs.appendChild(dismissBtn);
    }
    footer.appendChild(leftActs);

    const rightActs = document.createElement('div');
    rightActs.className = 'platform-pop-actions';

    const cancelBtn = document.createElement('button');
    cancelBtn.className = 'pop-cancel-btn';
    cancelBtn.textContent = '取消';
    cancelBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPushSettingsOpen = false;
      renderUI();
    });
    rightActs.appendChild(cancelBtn);

    const saveBtn = document.createElement('button');
    saveBtn.className = 'pop-confirm-btn';
    saveBtn.textContent = '✓ 保存生效';
    saveBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      const prevActive = countActiveDraftChannels(cloneDraftPushConfig(state.remotePush)).length > 0;
      const next = cloneDraftPushConfig(draftPushConfig);
      const nextActiveCount = countActiveDraftChannels(next).length;
      if (nextActiveCount > 0 && !prevActive) {
        next.enabled = true;
      }
      isPinnedOpen = true;
      isPushSettingsOpen = false;
      if (api.saveRemotePushConfig) api.saveRemotePushConfig(next);
      renderUI();
    });
    rightActs.appendChild(saveBtn);

    footer.appendChild(rightActs);
    pushPopoverEl.appendChild(footer);
  }

  function renderUsageStrip() {
    const snap = getUsageSnapshot();
    const budget = Math.max(0, Number(state.dailyTokenBudget) || 0);
    const ratio = budget > 0 ? snap.todayTotalTokens / budget : null;
    const isExceeded = ratio !== null && ratio >= 1.0;
    const isWarn = ratio !== null && ratio >= 0.8;

    usageStripEl.classList.toggle('warn', isWarn && !isExceeded);
    usageStripEl.classList.toggle('exceeded', isExceeded);
    usageStripIconEl.textContent = isWarn ? '⚠' : '⚡';
    usageStripTotalEl.textContent = `今日 ${formatTokens(snap.todayTotalTokens)}`;
    usageStripCaretEl.textContent = isUsagePopoverOpen ? '▴' : '▾';

    usageMiniBarEl.innerHTML = '';
    const appsMeta = new Map(getSupportedApps().map((a) => [a.id, a]));
    const shownApps = Array.isArray(snap.byApp) ? snap.byApp.slice(0, 4) : [];
    const displayedSum = Math.max(1, shownApps.reduce((acc, item) => acc + (Number(item.todayTokens) || 0), 0));

    if (isExceeded) {
      const seg = document.createElement('span');
      seg.className = 'usage-mini-seg';
      seg.style.width = '100%';
      seg.style.background = '#ff5c61';
      usageMiniBarEl.appendChild(seg);
    } else if (snap.todayTotalTokens > 0 && shownApps.length > 0) {
      const fillPct = ratio !== null ? Math.max(8, Math.min(100, ratio * 100)) : 100;
      const trackGroup = document.createElement('span');
      trackGroup.className = 'usage-mini-group';
      trackGroup.style.width = `${fillPct}%`;
      for (const item of shownApps) {
        const brand = getAppBrandStyle(item.app);
        const seg = document.createElement('span');
        seg.className = 'usage-mini-seg';
        seg.style.flex = `${Math.max(4, Math.round((item.todayTokens / displayedSum) * 1000))} 1 0%`;
        seg.style.background = brand.bar;
        trackGroup.appendChild(seg);
      }
      usageMiniBarEl.appendChild(trackGroup);
    }

    if (usageMiniLegendEl) {
      usageMiniLegendEl.innerHTML = '';
      if (snap.todayTotalTokens > 0 && Array.isArray(snap.byApp) && snap.byApp.length > 0) {
        const total = Math.max(1, snap.todayTotalTokens);
        const topTwo = snap.byApp.slice(0, 2);
        for (const item of topTwo) {
          const brand = getAppBrandStyle(item.app);
          const pct = Math.max(1, Math.round((item.todayTokens / total) * 100));
          const chip = document.createElement('span');
          chip.className = 'usage-legend-item';
          chip.innerHTML = `${brandLogoSvg(item.app, 9.5)}<span style="color:${brand.text}">${pct}%</span>`;
          usageMiniLegendEl.appendChild(chip);
        }
        if (snap.byApp.length > 2) {
          const more = document.createElement('span');
          more.className = 'usage-legend-more';
          more.textContent = `+${snap.byApp.length - 2}`;
          usageMiniLegendEl.appendChild(more);
        }
      }
    }

    if (snap.todayTotalTokens > 0 && Array.isArray(snap.byApp) && snap.byApp.length > 0) {
      const total = Math.max(1, snap.todayTotalTokens);
      const breakdownText = snap.byApp.slice(0, 5).map((item) => {
        const meta = appsMeta.get(item.app);
        const pct = Math.round((item.todayTokens / total) * 100);
        return `${meta ? meta.shortTag : item.app} ${formatTokens(item.todayTokens)} (${pct}%)`;
      }).join(' · ');
      usageStripEl.title = `今日各平台用量：${breakdownText}（点击查看详情与预算设置）`;
    } else {
      usageStripEl.title = '点击查看今日各平台本地 Token 用量与每日预算提醒设置';
    }

    usageStripTagEl.classList.remove('warn', 'exceeded');
    usageStripTagEl.style.color = '';
    if (ratio !== null) {
      const pct = Math.round(ratio * 100);
      usageStripTagEl.textContent = `预算 ${pct}%`;
      if (isExceeded) usageStripTagEl.classList.add('exceeded');
      else if (isWarn) usageStripTagEl.classList.add('warn');
    } else if (snap.codexRateLimits && snap.codexRateLimits.primaryUsedPercent != null) {
      const p = snap.codexRateLimits.primaryUsedPercent;
      usageStripTagEl.innerHTML = `${brandLogoSvg('codex', 9.5)}<span>5h ${p}%</span>`;
      if (p >= 80) usageStripTagEl.classList.add('warn');
      else usageStripTagEl.style.color = getAppBrandStyle('codex').text;
    } else if (snap.highContextTaskCount > 0) {
      usageStripTagEl.textContent = `${snap.highContextTaskCount} 个高上下文`;
      usageStripTagEl.classList.add('warn');
    } else if (snap.byApp && snap.byApp.length > 0) {
      const top = snap.byApp[0];
      const found = appsMeta.get(top.app);
      usageStripTagEl.innerHTML = `${brandLogoSvg(top.app, 9.5)}<span>${found ? found.shortTag : top.app} 最多</span>`;
      usageStripTagEl.style.color = getAppBrandStyle(top.app).text;
    } else {
      usageStripTagEl.textContent = '纯本地统计';
    }
  }

  function renderUsagePopover() {
    syncPickerOpenHeight();
    const show = isUsagePopoverOpen && state.isDrawerOpen;
    if (!show) {
      usageBackdropEl.classList.add('hidden');
      return;
    }
    usageBackdropEl.classList.remove('hidden');
    usagePopoverEl.innerHTML = '';

    const snap = getUsageSnapshot();
    const budget = Math.max(0, Number(state.dailyTokenBudget) || 0);
    const apps = getSupportedApps();
    const appMeta = new Map(apps.map((a) => [a.id, a]));

    const header = document.createElement('div');
    header.className = 'usage-pop-header';
    const title = document.createElement('span');
    title.className = 'usage-pop-title';
    title.textContent = '⚡ 今日本地用量统计';
    header.appendChild(title);
    const closeBtn = document.createElement('button');
    closeBtn.className = 'pop-close-btn';
    closeBtn.textContent = '✕';
    closeBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isUsagePopoverOpen = false;
      renderUI();
    });
    header.appendChild(closeBtn);
    usagePopoverEl.appendChild(header);

    const div1 = document.createElement('div');
    div1.className = 'platform-pop-divider';
    usagePopoverEl.appendChild(div1);

    const summaryRow = document.createElement('div');
    summaryRow.className = 'usage-pop-summary';
    const leftBig = document.createElement('div');
    leftBig.innerHTML = `<span class="usage-pop-big">${formatTokens(snap.todayTotalTokens)}</span><span class="usage-pop-unit">tokens</span>`;
    const rightCost = document.createElement('span');
    rightCost.className = 'usage-pop-cost';
    rightCost.textContent = snap.todayEstimatedCostUSD >= 0.01 ? `约 $${snap.todayEstimatedCostUSD.toFixed(2)}` : '纯本地估算';
    summaryRow.appendChild(leftBig);
    summaryRow.appendChild(rightCost);
    usagePopoverEl.appendChild(summaryRow);

    const sub = document.createElement('div');
    sub.className = 'usage-pop-sub';
    sub.textContent = `输入 ${formatTokens(snap.todayInputTokens)} · 输出 ${formatTokens(snap.todayOutputTokens)} · 缓存 ${formatTokens(snap.todayCacheTokens)}`;
    usagePopoverEl.appendChild(sub);

    const list = document.createElement('div');
    list.className = 'usage-pop-list';
    if (!snap.byApp || snap.byApp.length === 0) {
      const empty = document.createElement('div');
      empty.className = 'usage-pop-empty';
      empty.textContent = '今天还没有读取到已开启平台的本地 Token 记录';
      list.appendChild(empty);
    } else {
      const total = Math.max(1, snap.todayTotalTokens);
      for (const item of snap.byApp.slice(0, 6)) {
        const meta = appMeta.get(item.app);
        const brand = getAppBrandStyle(item.app);
        const pct = Math.round((item.todayTokens / total) * 100);
        const row = document.createElement('div');
        row.className = 'usage-pop-row';
        row.innerHTML = `${brandLogoSvg(item.app, 12.5)}<span class="usage-pop-name">${meta ? meta.shortTag : item.app}</span><span class="usage-pop-track"><span class="usage-pop-fill" style="width:${Math.max(4, pct)}%;background:${brand.bar}"></span></span><span class="usage-pop-val">${formatTokens(item.todayTokens)} (${pct}%)</span>`;
        list.appendChild(row);
      }
    }
    usagePopoverEl.appendChild(list);

    const div2 = document.createElement('div');
    div2.className = 'platform-pop-divider';
    usagePopoverEl.appendChild(div2);

    const budgetRow = document.createElement('div');
    budgetRow.className = 'usage-pop-budget';
    const bLabel = document.createElement('span');
    bLabel.className = 'usage-budget-label';
    bLabel.textContent = '日预算提醒';
    budgetRow.appendChild(bLabel);

    const pills = document.createElement('div');
    pills.className = 'usage-budget-pills';
    const presets = [
      { limit: 0, label: '关' },
      { limit: 5_000_000, label: '5M' },
      { limit: 10_000_000, label: '10M' },
      { limit: 20_000_000, label: '20M' },
      { limit: 50_000_000, label: '50M' },
    ];
    for (const p of presets) {
      const btn = document.createElement('button');
      btn.className = `usage-budget-btn${budget === p.limit ? ' active' : ''}`;
      btn.textContent = p.label;
      btn.addEventListener('click', (e) => {
        e.stopPropagation();
        isPinnedOpen = true;
        if (api.setDailyTokenBudget) api.setDailyTokenBudget(p.limit);
      });
      pills.appendChild(btn);
    }
    budgetRow.appendChild(pills);
    usagePopoverEl.appendChild(budgetRow);
  }

  function renderDockPopover() {
    syncPickerOpenHeight();
    const show = isDockPickerOpen && state.isDrawerOpen;
    if (!show) {
      dockBackdropEl.classList.add('hidden');
      return;
    }
    dockBackdropEl.classList.remove('hidden');
    dockPopoverEl.innerHTML = '';

    const header = document.createElement('div');
    header.className = 'dock-pop-header';

    const title = document.createElement('span');
    title.className = 'dock-pop-title';
    title.textContent = '停靠位置（上下横灯 · 左右竖灯）';
    header.appendChild(title);

    const closeBtn = document.createElement('button');
    closeBtn.className = 'pop-close-btn';
    closeBtn.title = '关闭';
    closeBtn.textContent = '✕';
    closeBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isDockPickerOpen = false;
      renderUI();
    });
    header.appendChild(closeBtn);
    dockPopoverEl.appendChild(header);

    const grid = document.createElement('div');
    grid.className = 'dock-screen-frame';
    const activeId = activeDockPresetId();
    for (const preset of DOCK_PRESET_UI) {
      const btn = document.createElement('button');
      btn.className = `dock-preset-btn${activeId === preset.id ? ' active' : ''}`;
      btn.innerHTML = `<span class="dock-preset-glyph">${preset.glyph}</span><span>${preset.label}</span>`;
      btn.addEventListener('click', (e) => {
        e.stopPropagation();
        isPinnedOpen = true;
        isDockPickerOpen = false;
        if (api.setDockPreset) {
          api.setDockPreset(preset.id);
        } else {
          api.cycleDockMode();
        }
        renderUI();
      });
      grid.appendChild(btn);
    }
    dockPopoverEl.appendChild(grid);

    const hint = document.createElement('div');
    hint.className = 'dock-pop-hint';
    hint.textContent = '单击红绿灯展开 · 按住拖动到屏幕四边：上下横灯 / 左右竖灯';
    dockPopoverEl.appendChild(hint);
  }

  function renderPlatformPopover() {
    syncPickerOpenHeight();
    const showPopover = isPlatformPickerOpen && state.isDrawerOpen;
    if (!showPopover) {
      platformBackdropEl.classList.add('hidden');
      return;
    }
    platformBackdropEl.classList.remove('hidden');
    platformPopoverEl.innerHTML = '';

    const apps = getSupportedApps();
    const committedDisabled = getDisabledSet();
    const draftEnabledCount = apps.filter((a) => !draftDisabledApps.has(a.id)).length;
    const isDraftAll = draftDisabledApps.size === 0;
    const isDraftNone = draftEnabledCount === 0;
    const hasChanges = !setsEqual(draftDisabledApps, committedDisabled);

    // Header: title + Select All / Clear All + Close X
    const header = document.createElement('div');
    header.className = 'platform-pop-header';

    const titleSpan = document.createElement('span');
    titleSpan.className = 'platform-pop-title';
    titleSpan.textContent = '监控的 Agent 平台';
    header.appendChild(titleSpan);

    const quickGroup = document.createElement('div');
    quickGroup.className = 'platform-pop-quick';

    const selectAllBtn = document.createElement('button');
    selectAllBtn.className = `pop-quick-btn${isDraftAll ? ' active-all' : ''}`;
    selectAllBtn.textContent = '全选';
    selectAllBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      draftDisabledApps = new Set();
      renderPlatformPopover();
    });
    quickGroup.appendChild(selectAllBtn);

    const clearAllBtn = document.createElement('button');
    clearAllBtn.className = `pop-quick-btn${isDraftNone ? ' active-none' : ''}`;
    clearAllBtn.textContent = '全不选';
    clearAllBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      draftDisabledApps = new Set(apps.map((a) => a.id));
      renderPlatformPopover();
    });
    quickGroup.appendChild(clearAllBtn);

    const closeBtn = document.createElement('button');
    closeBtn.className = 'pop-close-btn';
    closeBtn.title = '关闭并返回（不保存未确认改动）';
    closeBtn.textContent = '✕';
    closeBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPlatformPickerOpen = false;
      renderUI();
    });
    quickGroup.appendChild(closeBtn);

    header.appendChild(quickGroup);
    platformPopoverEl.appendChild(header);

    const sep1 = document.createElement('div');
    sep1.className = 'platform-pop-divider';
    platformPopoverEl.appendChild(sep1);

    const grid = document.createElement('div');
    grid.className = 'platform-pop-grid';
    for (const appInfo of apps) {
      const enabled = !draftDisabledApps.has(appInfo.id);
      const brand = getAppBrandStyle(appInfo.id);
      const row = document.createElement('button');
      row.className = `platform-pop-row${enabled ? ' checked' : ''}`;
      row.innerHTML = `<span class="pop-box" style="${enabled ? `background:${brand.primary};border-color:${brand.primary};color:#10141c` : ''}">${enabled ? '✓' : ''}</span><span class="pop-label">${appInfo.label}</span>${brandLogoSvg(appInfo.id, 11.5, !enabled)}`;
      row.addEventListener('click', (e) => {
        e.stopPropagation();
        if (draftDisabledApps.has(appInfo.id)) draftDisabledApps.delete(appInfo.id);
        else draftDisabledApps.add(appInfo.id);
        renderPlatformPopover();
      });
      grid.appendChild(row);
    }
    platformPopoverEl.appendChild(grid);

    const sep2 = document.createElement('div');
    sep2.className = 'platform-pop-divider';
    platformPopoverEl.appendChild(sep2);

    // Footer: summary + Cancel + Confirm
    const footer = document.createElement('div');
    footer.className = 'platform-pop-footer';

    const statusText = document.createElement('span');
    statusText.className = `platform-pop-count${isDraftNone ? ' warn' : ''}`;
    statusText.textContent = isDraftAll
      ? `全量监控 (${apps.length}/${apps.length})`
      : (isDraftNone ? '未选任何平台' : `已选 ${draftEnabledCount}/${apps.length}`);
    footer.appendChild(statusText);

    const actions = document.createElement('div');
    actions.className = 'platform-pop-actions';

    const cancelBtn = document.createElement('button');
    cancelBtn.className = 'pop-cancel-btn';
    cancelBtn.textContent = '取消';
    cancelBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPlatformPickerOpen = false;
      renderUI();
    });
    actions.appendChild(cancelBtn);

    const confirmBtn = document.createElement('button');
    confirmBtn.className = 'pop-confirm-btn';
    confirmBtn.textContent = hasChanges ? '✓ 确认应用' : '✓ 完成';
    confirmBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPinnedOpen = true;
      isPlatformPickerOpen = false;
      api.setDisabledApps(Array.from(draftDisabledApps));
      renderUI();
    });
    actions.appendChild(confirmBtn);

    footer.appendChild(actions);
    platformPopoverEl.appendChild(footer);
  }

  function renderFilters(counts) {
    filterRowEl.innerHTML = '';
    const defs = [
      { id: 'all', label: '全部', count: state.tasks.length, dot: null },
      { id: 'red', label: '待处理', count: counts.red, dot: '#ff545c' },
      { id: 'green', label: '已完成', count: counts.green, dot: '#38de8f' },
      { id: 'yellow', label: '进行中', count: counts.yellow, dot: '#fcc23d' },
    ];
    for (const f of defs) {
      const btn = document.createElement('button');
      btn.className = `filter-chip${state.selectedFilter === f.id ? ' active' : ''}`;
      const dotHtml = f.dot ? `<span class="filter-dot" style="background:${f.dot}"></span>` : '';
      const countHtml = f.count > 0 ? ` <span>${f.count}</span>` : '';
      btn.innerHTML = `${dotHtml}<span>${f.label}</span>${countHtml}`;
      btn.addEventListener('click', () => {
        isPinnedOpen = true;
        api.selectFilter(f.id);
      });
      filterRowEl.appendChild(btn);
    }

    const summary = getPlatformSummary();
    const platBtn = document.createElement('button');
    platBtn.className = `platform-trigger-btn${isPlatformPickerOpen || !summary.isAll ? ' active' : ''}`;
    platBtn.title = '勾选要监控的 AI Agent 平台（默认全量，取消勾选后停止该平台监控与亮灯）';
    platBtn.innerHTML = `<span class="platform-trigger-icon">⊞</span><span>平台：${summary.label}</span><span class="platform-trigger-caret">${isPlatformPickerOpen ? '▴' : '▾'}</span>`;
    platBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      isPinnedOpen = true;
      isDockPickerOpen = false;
      isUsagePopoverOpen = false;
      isPushSettingsOpen = false;
      if (!isPlatformPickerOpen) {
        draftDisabledApps = getDisabledSet();
      }
      isPlatformPickerOpen = !isPlatformPickerOpen;
      renderFilters(counts);
      renderPlatformPopover();
      renderDockPopover();
      renderUsagePopover();
      if (!isPushSettingsOpen || pushPopoverEl.childElementCount === 0) {
        renderPushPopover();
      } else {
        syncPickerOpenHeight();
      }
    });
    filterRowEl.appendChild(platBtn);
  }

  function renderTaskList() {
    const filtered = getFilteredTasks();
    taskViewportEl.innerHTML = '';
    taskViewportEl.classList.toggle('scrollable', filtered.length >= 3);

    if (filtered.length === 0) {
      const empty = document.createElement('div');
      empty.className = 'empty-state';
      const summary = getPlatformSummary();
      if (summary.enabledCount === 0) {
        empty.textContent = '当前未勾选任何 Agent 平台，请点击「平台」重新勾选';
      } else {
        empty.textContent = state.selectedFilter === 'all'
          ? '当前暂无进行中或未读的 AI 对话，桌面安静守护中 ✨'
          : '当前筛选下没有任务';
      }
      taskViewportEl.appendChild(empty);
      return;
    }

    const appLabels = {
      antigravity: 'Gemini',
      codex: 'Codex',
      claude: 'Claude',
      workbuddy: 'WorkBuddy',
      cursor: 'Cursor',
      qwenwork: '千问办公',
      opencode: 'OpenCode',
      cline: 'Cline/Roo',
    };

    for (const task of filtered) {
      const card = document.createElement('div');
      card.className = `task-card${state.jumpedTaskKey === task.uniqueKey ? ' jumped' : ''}`;

      const bar = document.createElement('div');
      bar.className = `task-bar ${task.state}`;

      const main = document.createElement('div');
      main.className = 'task-main';

      const topLine = document.createElement('div');
      topLine.className = 'task-top-line';

      const badge = document.createElement('span');
      badge.className = `app-badge ${task.app}`;
      badge.innerHTML = `${brandLogoSvg(task.app, 9.5)}<span>${appLabels[task.app] || task.app}</span>`;

      const titleEl = document.createElement('span');
      titleEl.className = 'task-title';
      titleEl.textContent = task.title;

      topLine.appendChild(badge);
      topLine.appendChild(titleEl);

      const subEl = document.createElement('div');
      subEl.className = 'task-sub';
      subEl.textContent = task.subtitle || (task.projectName ? `项目 · ${task.projectName}` : '');

      main.appendChild(topLine);
      main.appendChild(subEl);

      const right = document.createElement('div');
      right.className = 'task-right';

      const ctxMap = getUsageSnapshot().contextByTaskKey || {};
      const ctx = ctxMap[task.uniqueKey];
      if (ctx && ctx.percent >= 70) {
        const ctxEl = document.createElement('span');
        ctxEl.className = `context-badge${ctx.percent >= 90 ? ' hot' : ''}`;
        ctxEl.textContent = `上下文 ${ctx.percent}%`;
        ctxEl.title = `当前上下文已使用 ${ctx.percent}% (${formatTokens(ctx.usedTokens)} / ${formatTokens(ctx.windowTokens)})`;
        right.appendChild(ctxEl);
      }

      const timeEl = document.createElement('span');
      timeEl.className = 'task-time';
      timeEl.textContent = formatRelativeTime(task.updatedAtMs);
      right.appendChild(timeEl);

      if (task.state === 'green' || task.state === 'red') {
        const readBtn = document.createElement('button');
        readBtn.className = 'read-btn';
        readBtn.textContent = task.state === 'green' ? '已读' : '忽略';
        readBtn.addEventListener('click', (ev) => {
          ev.stopPropagation();
          api.markRead(task.uniqueKey);
        });
        right.appendChild(readBtn);
      }

      const jumpIcon = document.createElement('span');
      jumpIcon.className = 'jump-icon';
      jumpIcon.textContent = '↗';
      right.appendChild(jumpIcon);

      card.appendChild(bar);
      card.appendChild(main);
      card.appendChild(right);

      card.addEventListener('click', () => {
        api.jumpToTask(task.uniqueKey);
      });

      taskViewportEl.appendChild(card);
    }
  }

  function renderUI() {
    const counts = getCounts();
    const mood = getActiveMood();
    const theme = window.ISLAND_THEMES[state.theme] || window.ISLAND_THEMES.minimalCat;
    const dockMode = normalizedDockMode();

    // Stage root alignment classes
    stageRootEl.classList.remove('dock-topEdge', 'dock-bottomEdge', 'dock-leftEdge', 'dock-rightEdge', 'dock-floating', 'stage-compact', 'stage-expanded');
    stageRootEl.classList.add(`dock-${dockMode}`, state.isDrawerOpen ? 'stage-expanded' : 'stage-compact');

    // Shell classes
    shellEl.classList.toggle('compact', !state.isDrawerOpen);
    shellEl.classList.toggle('expanded', state.isDrawerOpen);
    shellEl.classList.remove('mode-topIsland', 'mode-topEdge', 'mode-bottomEdge', 'mode-leftEdge', 'mode-rightEdge', 'mode-floating');
    shellEl.classList.add(`mode-${dockMode}`);
    shellEl.classList.remove('mood-idle', 'mood-working', 'mood-done', 'mood-attention');
    shellEl.classList.add(`mood-${mood}`);
    if (mood === 'idle' && theme.chipAccent) {
      shellEl.style.setProperty('--glass-mood-glow', `${theme.chipAccent}38`);
    } else {
      shellEl.style.removeProperty('--glass-mood-glow');
    }

    // Live magnetic edge pull & lock-in classes during drag
    shellEl.classList.remove('magnet-locked', 'magnet-pull-top', 'magnet-pull-bottom', 'magnet-pull-left', 'magnet-pull-right');
    if (dragPreviewState && dragPreviewState.active) {
      if (dragPreviewState.snappedEdge) {
        shellEl.classList.add('magnet-locked', `magnet-pull-${dragPreviewState.snappedEdge}`);
      } else if (dragPreviewState.approachingEdge && (dragPreviewState.magnetStrength || 0) > 0.12) {
        shellEl.classList.add(`magnet-pull-${dragPreviewState.approachingEdge}`);
      }
    }

    compactBarEl.classList.toggle('hidden', state.isDrawerOpen);
    expandedContentEl.classList.toggle('hidden', !state.isDrawerOpen);

    // Traffic lights in compact bar
    for (const dot of trafficDots) {
      const f = dot.dataset.filter;
      const count = f === 'red' ? counts.red : (f === 'yellow' ? counts.yellow : counts.green);
      dot.classList.toggle('active', count > 0);
      dot.textContent = count > 0 ? (count > 9 ? '9+' : String(count)) : '';
    }

    // Expanded header & hero
    brandDotEl.style.background = window.MOOD_COLORS[mood];
    brandThemeTagEl.textContent = `皮肤 · ${theme.displayName}`;
    brandThemeTagEl.style.color = theme.chipAccent;
    heroHeadlineEl.textContent = theme.headline(mood, counts.red, counts.yellow, counts.green);

    if (pokeToast) {
      heroSubtitleEl.textContent = pokeToast;
      heroSubtitleEl.classList.add('toast');
    } else {
      const parts = [];
      if (counts.red > 0) parts.push(`${counts.red} 待处理`);
      if (counts.yellow > 0) parts.push(`${counts.yellow} 进行中`);
      if (counts.green > 0) parts.push(`${counts.green} 已完成未读`);
      heroSubtitleEl.textContent = parts.length > 0 ? parts.join(' · ') : theme.idleSub;
      heroSubtitleEl.classList.remove('toast');
    }

    heroMarkAllBtn.classList.toggle('hidden', counts.green <= 0);

    if (state.isDrawerOpen) {
      renderThemeStrip();
      renderFilters(counts);
      renderTaskList();
      renderUsageStrip();
      renderPlatformPopover();
      renderDockPopover();
      renderUsagePopover();
      if (!isPushSettingsOpen || pushPopoverEl.childElementCount === 0) {
        renderPushPopover();
      } else {
        syncPickerOpenHeight();
      }
    } else {
      isPlatformPickerOpen = false;
      isDockPickerOpen = false;
      isUsagePopoverOpen = false;
      isPushSettingsOpen = false;
      expandedContentEl.classList.remove('picker-open', 'push-open');
      platformBackdropEl.classList.add('hidden');
      dockBackdropEl.classList.add('hidden');
      usageBackdropEl.classList.add('hidden');
      pushBackdropEl.classList.add('hidden');
    }

    // Footer controls
    hookDot.style.background = state.isClaudeHookInstalled ? '#38de8f' : '#ff9a42';
    hookLabel.textContent = state.isClaudeHookInstalled ? 'Claude Hook 已开' : '开 Claude Hook';
    hookBtn.classList.toggle('active', state.isClaudeHookInstalled);

    autoreadDot.style.background = state.autoReadGreen ? '#38de8f' : 'rgba(255,255,255,0.35)';
    autoreadBtn.classList.toggle('active', state.autoReadGreen);

    const hasAnyPushChannel = (() => {
      if (!state.remotePush || !state.remotePush.enabled) return false;
      const cc = state.remotePush.channelConfigs;
      if (cc && typeof cc === 'object' && Object.keys(cc).length > 0) {
        return Object.values(cc).some((v) => v && v.enabled && String(v.endpointURL || '').trim());
      }
      return Boolean(String(state.remotePush.endpointURL || '').trim());
    })();
    pushBtn.classList.toggle('push-on', hasAnyPushChannel);
    pushBtn.classList.toggle('active', isPushSettingsOpen);

    const activePresetObj = DOCK_PRESET_UI.find((p) => p.id === activeDockPresetId()) || DOCK_PRESET_UI[1];
    dockBtn.textContent = `${activePresetObj.label} ${isDockPickerOpen ? '▴' : '▾'}`;
    dockBtn.classList.toggle('active', isDockPickerOpen || dockMode !== 'topEdge');
    hoverBtn.classList.toggle('active', state.hoverToExpand);

    invalidateShellRect();
    ensureAnimationLoop();
  }

  // Click bindings (short click opens drawer; dragging >= 4px never triggers click)
  compactBarEl.addEventListener('click', (e) => {
    if (didDragMove) return;
    if (e.target && e.target.closest && e.target.closest('.traffic-dot')) return;
    isPinnedOpen = true;
    api.setDrawerOpen(true, 'all', true);
  });

  compactPetBtn.addEventListener('click', (e) => {
    e.stopPropagation();
    if (didDragMove) return;
    isPinnedOpen = true;
    api.setDrawerOpen(true, 'all', true);
  });

  for (const dot of trafficDots) {
    dot.addEventListener('click', (e) => {
      e.stopPropagation();
      if (didDragMove) return;
      isPinnedOpen = true;
      api.setDrawerOpen(true, dot.dataset.filter, true);
    });
  }

  collapseBtn.addEventListener('click', () => {
    isPlatformPickerOpen = false;
    isDockPickerOpen = false;
    isUsagePopoverOpen = false;
    isPushSettingsOpen = false;
    isPinnedOpen = false;
    api.setDrawerOpen(false);
  });

  heroMarkAllBtn.addEventListener('click', () => {
    isPinnedOpen = true;
    api.markAllGreenRead();
  });

  platformBackdropEl.addEventListener('click', () => {
    isPlatformPickerOpen = false;
    renderUI();
  });

  platformPopoverEl.addEventListener('click', (e) => {
    e.stopPropagation();
  });

  dockBackdropEl.addEventListener('click', () => {
    isDockPickerOpen = false;
    renderUI();
  });

  dockPopoverEl.addEventListener('click', (e) => {
    e.stopPropagation();
  });

  usageStripEl.addEventListener('click', (e) => {
    e.stopPropagation();
    isPinnedOpen = true;
    isPlatformPickerOpen = false;
    isDockPickerOpen = false;
    isPushSettingsOpen = false;
    const willOpen = !isUsagePopoverOpen;
    isUsagePopoverOpen = willOpen;
    if (willOpen && api && typeof api.refreshNow === 'function') {
      api.refreshNow();
    }
    renderUI();
  });

  usageBackdropEl.addEventListener('click', () => {
    isUsagePopoverOpen = false;
    renderUI();
  });

  usagePopoverEl.addEventListener('click', (e) => {
    e.stopPropagation();
  });

  pushBtn.addEventListener('click', (e) => {
    e.stopPropagation();
    isPinnedOpen = true;
    isPlatformPickerOpen = false;
    isDockPickerOpen = false;
    isUsagePopoverOpen = false;
    if (!isPushSettingsOpen) {
      draftPushConfig = cloneDraftPushConfig(state.remotePush);
      pushTestStatus = null;
    }
    isPushSettingsOpen = !isPushSettingsOpen;
    renderUI();
  });

  pushBackdropEl.addEventListener('click', () => {
    isPushSettingsOpen = false;
    renderUI();
  });

  pushPopoverEl.addEventListener('click', (e) => {
    e.stopPropagation();
  });

  if (api.onOpenPushSettings) {
    api.onOpenPushSettings(() => {
      isPinnedOpen = true;
      isPlatformPickerOpen = false;
      isDockPickerOpen = false;
      isUsagePopoverOpen = false;
      draftPushConfig = cloneDraftPushConfig(state.remotePush);
      pushTestStatus = null;
      isPushSettingsOpen = true;
      renderUI();
    });
  }

  heroAvatarBtn.addEventListener('click', () => {
    isPinnedOpen = true;
    lastPokeTime = performance.now() / 1000;
    const theme = window.ISLAND_THEMES[state.theme] || window.ISLAND_THEMES.minimalCat;
    const nextCount = (state.pokeNonce || 0) + 1;
    const pokeIdx = state.theme === 'silverCoffee'
      ? Math.max(0, nextCount - 1) % theme.pokes.length
      : nextCount % theme.pokes.length;
    showToast(theme.pokes[pokeIdx], state.theme === 'silverCoffee' ? 4200 : 2200);
    api.pokeCompanion();
  });

  hookBtn.addEventListener('click', async () => {
    isPinnedOpen = true;
    const res = await api.toggleClaudeHook();
    if (res && res.error) {
      showToast(`Hook 失败：${res.error}`, 3500);
    } else if (res && res.installed) {
      showToast('已启用 Claude Code 实时审批 Hook ✓');
    } else {
      showToast('已关闭 Claude Code Hook');
    }
  });

  autoreadBtn.addEventListener('click', () => {
    isPinnedOpen = true;
    api.toggleAutoReadGreen();
  });

  dockBtn.addEventListener('click', (e) => {
    e.stopPropagation();
    isPinnedOpen = true;
    isPlatformPickerOpen = false;
    isUsagePopoverOpen = false;
    isPushSettingsOpen = false;
    isDockPickerOpen = !isDockPickerOpen;
    renderUI();
  });

  hoverBtn.addEventListener('click', () => {
    isPinnedOpen = true;
    api.toggleHoverExpand();
  });

  refreshBtn.addEventListener('click', () => {
    isPinnedOpen = true;
    api.refreshNow();
    showToast('已刷新状态 ✓', 1200);
  });

  // Animation loop — pauses automatically when island is hidden / locked / fullscreen-hidden (0% CPU/GPU)
  let rafTickCount = 0;
  let cachedShellRect = null;
  let shellRectDirty = true;
  let wasExcursionDrawn = false;

  function invalidateShellRect() {
    shellRectDirty = true;
  }

  if (typeof ResizeObserver === 'function') {
    const shellRO = new ResizeObserver(invalidateShellRect);
    shellRO.observe(shellEl);
  }
  window.addEventListener('resize', invalidateShellRect);
  shellEl.addEventListener('transitionend', invalidateShellRect);

  function getShellRectForExcursion() {
    if (shellRectDirty || !cachedShellRect || cachedShellRect.width < 40) {
      cachedShellRect = shellEl.getBoundingClientRect();
      shellRectDirty = false;
    }
    return cachedShellRect;
  }

  function tick(nowMs) {
    if (!state.isIslandVisible || state.isAnimationPaused) {
      rafId = null;
      return;
    }

    const mood = getActiveMood();
    const t = nowMs / 1000;
    const pokeAge = t - lastPokeTime;
    const moodCameoAge = t - lastMoodCameoTime;
    const doneAge = t - lastDoneEnteredTime;
    const arrivalAge = t - lastArrivalTime;
    // Exact integer-divisor VSync lock:
    // - Calm idle (compact, no active poke): ~28–30 FPS to halve idle CPU & GPU draw
    // - Battery: steady ~60 FPS integer divisor (zero 3:2 pulldown judder)
    // - AC active: 1:1 VSync up to 165Hz, smoothly capped at 120 FPS on 240Hz/360Hz monitors
    const displayHz = Math.max(60, Math.round(Number(state.displayRefreshHz) || 60));
    const isCalmIdle = mood === 'idle' && !state.isDrawerOpen && pokeAge > 4.4 && arrivalAge > 3;
    const stride = isCalmIdle
      ? Math.max(1, Math.floor(displayHz / 28))
      : (state.isOnBattery
        ? Math.max(1, Math.floor(displayHz / 58))
        : Math.max(1, Math.round(displayHz / 120)));
    const shouldDraw = (rafTickCount % stride) === 0;
    rafTickCount = (rafTickCount + 1) % 3600;
    if (shouldDraw) {
      lastFrameMs = nowMs;

      const dockMode = normalizedDockMode();
      const isCompactSide = !state.isDrawerOpen && (dockMode === 'leftEdge' || dockMode === 'rightEdge');

      if (!state.isDrawerOpen) {
        window.CompanionCanvas.renderStageCanvas(compactCanvas, {
          themeId: state.theme,
          mood,
          t,
          pokeAge,
          moodCameoAge,
          doneAge,
          arrivalAge,
          wasUrgentRecall,
          allowExcursionHandoff: !isCompactSide && state.theme !== 'silverCoffee',
          isCompactStage: true,
          isVerticalSide: isCompactSide,
          dockMode,
          pokeNonce: state.pokeNonce,
        });
      } else {
        window.CompanionCanvas.renderStageCanvas(heroCanvas, {
          themeId: state.theme,
          mood,
          t,
          pokeAge,
          moodCameoAge,
          doneAge,
          arrivalAge,
          wasUrgentRecall,
          allowExcursionHandoff: false,
          isCompactStage: false,
          pokeNonce: state.pokeNonce,
        });
      }

      const excursionActive = state.theme !== 'silverCoffee'
        && !isCompactSide
        && window.CompanionCanvas.ExcursionClock.phase(t, mood).isOutside;
      if (excursionActive) {
        const islandRect = getShellRectForExcursion();
        window.CompanionCanvas.renderExcursionCanvas(excursionCanvas, islandRect, {
          themeId: state.theme,
          mood,
          t,
          pokeAge,
          isExpanded: state.isDrawerOpen,
          dockMode,
        });
        wasExcursionDrawn = true;
      } else if (wasExcursionDrawn) {
        window.CompanionCanvas.clearExcursionCanvas(excursionCanvas);
        wasExcursionDrawn = false;
      }
    }

    rafId = requestAnimationFrame(tick);
  }

  function ensureAnimationLoop() {
    const shouldRun = Boolean(state.isIslandVisible && !state.isAnimationPaused);
    if (shouldRun && rafId === null) {
      rafId = requestAnimationFrame(tick);
    } else if (!shouldRun && rafId !== null) {
      cancelAnimationFrame(rafId);
      rafId = null;
    }
  }

  function evaluateSoundAlerts() {
    if (state.previewMoodOverride) return;
    if (!didSeedAlertSounds) {
      didSeedAlertSounds = true;
      for (const task of state.tasks) {
        if (task.state === 'red' || task.state === 'green') {
          seenAlertTaskStamps.set(task.uniqueKey, `${task.state}:${Math.floor(task.stateTimestamp || 0)}`);
        }
      }
      return;
    }

    let chimeKind = null;
    for (const task of state.tasks) {
      if (task.state !== 'red' && task.state !== 'green') continue;
      const sig = `${task.state}:${Math.floor(task.stateTimestamp || 0)}`;
      if (seenAlertTaskStamps.get(task.uniqueKey) !== sig) {
        seenAlertTaskStamps.set(task.uniqueKey, sig);
        if (task.state === 'red') chimeKind = 'red';
        else if (!chimeKind) chimeKind = 'green';
      }
    }
    if (seenAlertTaskStamps.size > 200) {
      const activeKeys = new Set(state.tasks.map((t) => t.uniqueKey));
      for (const k of Array.from(seenAlertTaskStamps.keys())) {
        if (!activeKeys.has(k)) seenAlertTaskStamps.delete(k);
      }
    }
    if (chimeKind && state.soundAlerts) {
      playAlertChime(chimeKind);
    }
  }

  function applyIncomingState(next) {
    const oldMood = prevMood;
    const oldPoke = state.pokeNonce;
    state = { ...state, ...next };
    const newMood = getActiveMood();

    if (newMood !== oldMood) {
      const nowSec = performance.now() / 1000;
      if (newMood === 'attention' || newMood === 'done') {
        lastMoodCameoTime = nowSec;
      }
      if (newMood === 'done') {
        lastDoneEnteredTime = nowSec;
      }
      if (newMood === 'attention' || (oldMood === 'working' && newMood !== 'working')) {
        wasUrgentRecall = newMood === 'attention';
        lastArrivalTime = nowSec;
      }
      prevMood = newMood;
    }
    if (state.pokeNonce !== oldPoke) {
      lastPokeTime = performance.now() / 1000;
    }
    if (!state.isDrawerOpen) {
      isPinnedOpen = false;
    }
    evaluateSoundAlerts();
    const budget = Math.max(0, Number(state.dailyTokenBudget) || 0);
    const snap = getUsageSnapshot();
    if (budget > 0 && snap.todayTotalTokens > 0) {
      const ratio = snap.todayTotalTokens / budget;
      if (ratio >= 0.8) {
        const now = new Date();
        const key = `${now.getFullYear()}-${now.getMonth() + 1}-${now.getDate()}-${ratio >= 1.0 ? 'over' : 'warn'}`;
        if (lastBudgetToastDayKey !== key) {
          lastBudgetToastDayKey = key;
          const pct = Math.round(ratio * 100);
          showToast(ratio >= 1.0 ? `今日 Token 用量已达 ${pct}%，超过预算啦` : `今日 Token 用量已达 ${pct}%，注意节流哦～`, 4000);
          return;
        }
      }
    }
    renderUI();
  }

  if (api.onDragPreview) {
    api.onDragPreview((preview) => {
      if (preview && preview.active) {
        dragPreviewState = preview;
      } else {
        dragPreviewState = null;
      }
      renderUI();
    });
  }

  if (api.onSnapSettle) {
    api.onSnapSettle((info) => {
      const mode = info && info.dockMode ? info.dockMode : normalizedDockMode();
      const edge = mode === 'topEdge' ? 'top'
        : mode === 'bottomEdge' ? 'bottom'
          : mode === 'leftEdge' ? 'left'
            : mode === 'rightEdge' ? 'right' : null;
      shellEl.classList.remove('snap-settle-top', 'snap-settle-bottom', 'snap-settle-left', 'snap-settle-right');
      if (!edge || state.isDrawerOpen) return;
      void shellEl.offsetWidth;
      shellEl.classList.add(`snap-settle-${edge}`);
      clearTimeout(snapSettleTimer);
      snapSettleTimer = setTimeout(() => {
        shellEl.classList.remove('snap-settle-top', 'snap-settle-bottom', 'snap-settle-left', 'snap-settle-right');
      }, 360);
    });
  }

  api.onStateUpdate(applyIncomingState);
  api.getInitialState().then(applyIncomingState);
})();
