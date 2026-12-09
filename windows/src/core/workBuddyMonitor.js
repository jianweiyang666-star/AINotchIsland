'use strict';

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { SQLiteReader } = require('./sqliteReader');
const { AIApp, cleanTitle, makeUniqueKey } = require('./models');

const MAX_IN_FLIGHT_AGE_MS = 30 * 60 * 1000;
const MAX_CLOUD_IN_FLIGHT_ROW_AGE_MS = 7 * 24 * 3600 * 1000;

const RUNNING_STATUSES = new Set(['planning', 'working', 'streaming', 'running', 'in_progress']);
const EXPLICIT_WAITING_STATUSES = new Set(['waiting_permission', 'waiting_question', 'paused']);

function computeWorkBuddyLauncherHash(userProfile) {
  const mod = 2147483648;
  let h = 0;
  const text = String(userProfile || '');
  for (let i = 0; i < text.length; i += 1) {
    h = (h * 31 + text.charCodeAt(i)) % mod;
  }
  return h.toString(16).toLowerCase();
}

function defaultWorkBuddyDbPath() {
  return path.join(os.homedir(), '.workbuddy', 'workbuddy.db');
}

function discoverWorkBuddyDbPaths({
  env = process.env,
  homedir = os.homedir(),
  platform = process.platform,
} = {}) {
  const candidates = [];
  const seen = new Set();

  const addCandidate = (p) => {
    if (!p || typeof p !== 'string') return;
    const resolved = path.resolve(p);
    const key = platform === 'win32' ? resolved.toLowerCase() : resolved;
    if (seen.has(key)) return;
    seen.add(key);
    if (fs.existsSync(resolved)) {
      candidates.push(resolved);
    }
  };

  for (const envKey of ['WORKBUDDY_CONFIG_DIR', 'CODEBUDDY_CONFIG_DIR']) {
    const raw = env[envKey] && String(env[envKey]).trim();
    if (raw) {
      addCandidate(path.join(raw, 'workbuddy.db'));
    }
  }

  const dataFolderName = (env.WORKBUDDY_DATA_FOLDER_NAME && String(env.WORKBUDDY_DATA_FOLDER_NAME).trim()) || '.workbuddy';
  addCandidate(path.join(homedir, dataFolderName, 'workbuddy.db'));
  addCandidate(path.join(homedir, '.workbuddy', 'workbuddy.db'));
  addCandidate(path.join(homedir, '.codebuddy', 'workbuddy.db'));

  if (env.WORKBUDDY_FALLBACK_HOME && String(env.WORKBUDDY_FALLBACK_HOME).trim()) {
    addCandidate(path.join(String(env.WORKBUDDY_FALLBACK_HOME).trim(), '.workbuddy', 'workbuddy.db'));
  }
  if (env.WORKBUDDY_STALE_FALLBACK_CONFIG_DIR && String(env.WORKBUDDY_STALE_FALLBACK_CONFIG_DIR).trim()) {
    addCandidate(path.join(String(env.WORKBUDDY_STALE_FALLBACK_CONFIG_DIR).trim(), 'workbuddy.db'));
  }

  // On Windows, WorkBuddy's launcher redirects non-ASCII / space usernames (very common on Chinese Windows)
  // to %PROGRAMDATA%\WorkBuddy\users\<hash>\.workbuddy\workbuddy.db or C:\WorkBuddy-env\<hash>\.workbuddy\workbuddy.db.
  if (platform === 'win32') {
    const brandName = (env.WORKBUDDY_BRAND_NAME && String(env.WORKBUDDY_BRAND_NAME).trim()) || 'WorkBuddy';
    const origProfile = (env.WORKBUDDY_ORIGINAL_USERPROFILE && String(env.WORKBUDDY_ORIGINAL_USERPROFILE).trim())
      || (env.USERPROFILE && String(env.USERPROFILE).trim())
      || homedir;
    const programData = (env.PROGRAMDATA && String(env.PROGRAMDATA).trim()) || 'C:\\ProgramData';
    const hash = computeWorkBuddyLauncherHash(origProfile);

    const programUsersRoot = path.join(programData, brandName, 'users');
    addCandidate(path.join(programUsersRoot, hash, '.workbuddy', 'workbuddy.db'));
    addCandidate(path.join('C:\\WorkBuddy-env', hash, '.workbuddy', 'workbuddy.db'));

    // Also scan sibling hash folders in case USERPROFILE casing or launcher hash changed
    for (const parentRoot of [programUsersRoot, 'C:\\WorkBuddy-env']) {
      try {
        if (!fs.existsSync(parentRoot)) continue;
        for (const entry of fs.readdirSync(parentRoot, { withFileTypes: true })) {
          if (!entry.isDirectory()) continue;
          addCandidate(path.join(parentRoot, entry.name, '.workbuddy', 'workbuddy.db'));
        }
      } catch {}
    }
  }

  return candidates;
}

function normalizeTimestampMs(raw) {
  const n = Number(raw);
  if (!Number.isFinite(n) || n <= 0) return null;
  return n < 1e12 ? n * 1000 : n;
}

function databaseMtimeMs(dbPath) {
  let latest = 0;
  for (const p of [dbPath, `${dbPath}-wal`]) {
    try {
      const st = fs.statSync(p);
      if (st.mtimeMs > latest) latest = st.mtimeMs;
    } catch {}
  }
  return latest > 0 ? latest : null;
}

function statusPriority(rawStatus) {
  if (!rawStatus) return 3;
  if (rawStatus.kind === 'needsInput') return 0;
  if (rawStatus.kind === 'running') return 1;
  if (rawStatus.kind === 'completed') return 2;
  return 3;
}

class WorkBuddyMonitor {
  constructor({ databasePath = null, databasePaths = null, sqliteReader = new SQLiteReader() } = {}) {
    this.explicitDatabasePaths = Array.isArray(databasePaths)
      ? databasePaths
      : (databasePath ? [databasePath] : null);
    this.sqliteReader = sqliteReader;
    this.lastRowsByPath = new Map();
    this.lastSuccessfulAtByPath = new Map();
    this.cacheTTLMs = 30_000;
  }

  _resolvePaths() {
    if (this.explicitDatabasePaths) {
      return this.explicitDatabasePaths.filter((p) => p && fs.existsSync(p));
    }
    return discoverWorkBuddyDbPaths();
  }

  poll(now = new Date()) {
    const dbPaths = this._resolvePaths();
    if (dbPaths.length === 0) return [];

    const nowMs = now.getTime();
    // Bucket SQL cutoff to 60s so SQLiteReader's signature cache still hits cleanly when idle;
    // exact MAX_IN_FLIGHT_AGE_MS filtering still runs in JS below.
    const oldestInFlightBucket = Math.floor((nowMs - MAX_IN_FLIGHT_AGE_MS) / 60_000) * 60_000;
    const runningStatusSQL = "'planning', 'working', 'streaming', 'running', 'in_progress'";
    const trackedStatusSQL = `'pending', 'waiting_permission', 'waiting_question', 'paused', ${runningStatusSQL}, 'completed'`;

    // Tier 1: WorkBuddy 5.x unified schema (local + cloud, deleted_at IS NULL OR deleted_at < 0)
    const primarySQL = `
      SELECT id, cwd, title, custom_title, status, created_at, updated_at, last_activity_at,
             transport, session_settings
      FROM sessions
      WHERE (deleted_at IS NULL OR deleted_at < 0)
        AND COALESCE(is_background_automation, 0) = 0
        AND lower(status) IN (${trackedStatusSQL})
        AND (
          lower(status) <> 'pending'
          OR lower(COALESCE(transport, 'local')) = 'cloud'
          OR last_activity_at > created_at
          OR updated_at > created_at
        )
        AND (
          lower(status) NOT IN (${runningStatusSQL})
          OR lower(COALESCE(transport, 'local')) = 'cloud'
          OR updated_at >= ${oldestInFlightBucket}
          OR last_activity_at >= ${oldestInFlightBucket}
        )
      ORDER BY CASE WHEN lower(status) = 'completed' THEN 1 ELSE 0 END,
               COALESCE(last_activity_at, updated_at, created_at) DESC
      LIMIT 80
    `;

    // Tier 2: Pre-0012 schema (without transport / session_settings columns)
    const fallbackNoTransportSQL = `
      SELECT id, cwd, title, custom_title, status, created_at, updated_at, last_activity_at
      FROM sessions
      WHERE (deleted_at IS NULL OR deleted_at < 0)
        AND COALESCE(is_background_automation, 0) = 0
        AND lower(status) IN (${trackedStatusSQL})
        AND (lower(status) <> 'pending' OR last_activity_at > created_at OR updated_at > created_at)
        AND (lower(status) NOT IN (${runningStatusSQL}) OR updated_at >= ${oldestInFlightBucket} OR last_activity_at >= ${oldestInFlightBucket})
      ORDER BY CASE WHEN lower(status) = 'completed' THEN 1 ELSE 0 END,
               COALESCE(last_activity_at, updated_at, created_at) DESC
      LIMIT 80
    `;

    // Tier 3: Minimal legacy schema (only core columns)
    const minimalFallbackSQL = `
      SELECT id, cwd, title, status, created_at, updated_at
      FROM sessions
      WHERE (deleted_at IS NULL OR deleted_at < 0)
        AND lower(status) IN (${trackedStatusSQL})
        AND (lower(status) <> 'pending' OR updated_at > created_at)
        AND (lower(status) NOT IN (${runningStatusSQL}) OR updated_at >= ${oldestInFlightBucket})
      ORDER BY CASE WHEN lower(status) = 'completed' THEN 1 ELSE 0 END,
               COALESCE(updated_at, created_at) DESC
      LIMIT 80
    `;

    const mergedById = new Map();

    for (const dbPath of dbPaths) {
      const queried = this.sqliteReader.queryOptional(dbPath, primarySQL)
        ?? this.sqliteReader.queryOptional(dbPath, fallbackNoTransportSQL)
        ?? this.sqliteReader.queryOptional(dbPath, minimalFallbackSQL);

      let activeRows;
      if (queried) {
        this.lastRowsByPath.set(dbPath, queried);
        this.lastSuccessfulAtByPath.set(dbPath, nowMs);
        activeRows = queried;
      } else {
        const lastOk = this.lastSuccessfulAtByPath.get(dbPath) || 0;
        if (nowMs - lastOk <= this.cacheTTLMs) {
          activeRows = this.lastRowsByPath.get(dbPath) || [];
        } else {
          continue;
        }
      }

      const dbMtime = databaseMtimeMs(dbPath);
      const isDatabaseRecentlyActive = dbMtime !== null
        && (nowMs - dbMtime) >= -60_000
        && (nowMs - dbMtime) <= MAX_IN_FLIGHT_AGE_MS;

      for (const row of activeRows) {
        const obs = WorkBuddyMonitor.parseSessionRow(row, nowMs, isDatabaseRecentlyActive);
        if (!obs) continue;

        const existing = mergedById.get(obs.conversationId);
        if (!existing) {
          mergedById.set(obs.conversationId, obs);
        } else {
          const pNew = statusPriority(obs.rawStatus);
          const pOld = statusPriority(existing.rawStatus);
          if (pNew < pOld || (pNew === pOld && obs.updatedAt.getTime() > existing.updatedAt.getTime())) {
            mergedById.set(obs.conversationId, obs);
          }
        }
      }
    }

    const results = Array.from(mergedById.values());
    results.sort((a, b) => {
      const pa = statusPriority(a.rawStatus);
      const pb = statusPriority(b.rawStatus);
      if (pa !== pb) return pa - pb;
      return b.updatedAt.getTime() - a.updatedAt.getTime();
    });
    return results;
  }

  static parseSessionRow(row, nowMs, isDatabaseRecentlyActive = false) {
    const id = row && row.id ? String(row.id).trim() : '';
    if (!id) return null;

    if (typeof row.session_settings === 'string'
        && (row.session_settings.includes('"wbHomeTaskPrewarm":"1"') || row.session_settings.includes('"wbHomeTaskPrewarm": "1"'))) {
      return null;
    }

    const createdMs = normalizeTimestampMs(row.created_at);
    const updatedMs = normalizeTimestampMs(row.updated_at) ?? createdMs;
    if (!updatedMs) return null;

    const activityMs = normalizeTimestampMs(row.last_activity_at);
    const eventMs = activityMs ?? updatedMs;
    const latestInFlightMs = Math.max(updatedMs, activityMs ?? updatedMs);
    const stamp = eventMs / 1000;
    const transport = String(row.transport || 'local').trim().toLowerCase();
    const isCloud = transport === 'cloud';
    const statusLower = String(row.status || '').trim().toLowerCase();

    let rawStatus;
    let subtitle;

    if (EXPLICIT_WAITING_STATUSES.has(statusLower)) {
      let reason = '等待你确认、选择或输入';
      if (statusLower === 'waiting_permission') reason = '等待你审批权限';
      else if (statusLower === 'waiting_question') reason = '等待你回答问题';
      else if (statusLower === 'paused') reason = '任务已暂停，等你确认';
      subtitle = isCloud ? `云端 · ${reason}` : reason;
      rawStatus = { kind: 'needsInput', reason: subtitle, stamp: Math.max(stamp, updatedMs / 1000) };
    } else if (statusLower === 'pending') {
      // WorkBuddy stores brand-new untouched local chats with default status 'Pending'
      // where updated_at == created_at and last_activity_at is NULL or == created_at.
      let hasActivity = false;
      if (isCloud) {
        hasActivity = true;
      } else if (createdMs) {
        const activityMoved = activityMs !== null && activityMs > createdMs;
        const updatedMoved = updatedMs > createdMs;
        hasActivity = activityMoved || updatedMoved;
      } else {
        hasActivity = true;
      }
      if (!hasActivity) return null;
      const reason = '等待你确认、选择或输入';
      subtitle = isCloud ? `云端 · ${reason}` : reason;
      rawStatus = { kind: 'needsInput', reason: subtitle, stamp: Math.max(stamp, updatedMs / 1000) };
    } else if (RUNNING_STATUSES.has(statusLower)) {
      const ageMs = nowMs - latestInFlightMs;
      const isFreshLocal = ageMs <= MAX_IN_FLIGHT_AGE_MS;
      const isFreshCloud = isCloud && isDatabaseRecentlyActive && ageMs <= MAX_CLOUD_IN_FLIGHT_ROW_AGE_MS;
      if (!isFreshLocal && !isFreshCloud) return null;
      subtitle = isCloud ? '云端 · 正在运行中' : '正在运行中';
      rawStatus = { kind: 'running' };
    } else if (statusLower === 'completed') {
      subtitle = isCloud ? '云端 · 已完成，待查看' : '已完成，待查看';
      rawStatus = { kind: 'completed', stamp };
    } else {
      return null;
    }

    const customTitle = row.custom_title ? String(row.custom_title).trim() : '';
    const title = cleanTitle(customTitle || row.title, isCloud ? 'WorkBuddy 云端对话' : 'WorkBuddy 对话');
    const cwd = row.cwd ? String(row.cwd).trim() : '';
    const projectName = cwd ? path.basename(cwd) : (isCloud ? '云端' : null);

    return {
      uniqueKey: makeUniqueKey(AIApp.workBuddy, id),
      app: AIApp.workBuddy,
      conversationId: id,
      title,
      subtitle,
      rawStatus,
      updatedAt: new Date(rawStatus.kind === 'running' ? latestInFlightMs : eventMs),
      projectName,
    };
  }
}

module.exports = {
  WorkBuddyMonitor,
  defaultWorkBuddyDbPath,
  discoverWorkBuddyDbPaths,
  computeWorkBuddyLauncherHash,
};
