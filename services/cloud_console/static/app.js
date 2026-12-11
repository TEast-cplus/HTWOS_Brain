const STORAGE_DISMISS = "htwos_cloud_dismissed_tasks";

const state = {
  selectedTaskId: null,
  timer: null,
  dismissedTaskIds: new Set(),
  /** 仅首屏自动选中第一条，避免刷新抢焦点 */
  didInitialSelect: false,
  listCleared: false,
};

function loadDismissed() {
  try {
    const raw = sessionStorage.getItem(STORAGE_DISMISS);
    if (raw) state.dismissedTaskIds = new Set(JSON.parse(raw));
  } catch {
    state.dismissedTaskIds = new Set();
  }
}

function saveDismissed() {
  sessionStorage.setItem(
    STORAGE_DISMISS,
    JSON.stringify([...state.dismissedTaskIds])
  );
}

const $ = (sel) => document.querySelector(sel);

async function fetchJson(url) {
  const r = await fetch(url);
  if (!r.ok) throw new Error(`${r.status} ${url}`);
  return r.json();
}

function stateBadge(s) {
  const map = {
    RUNNING: "运行中",
    SUCCEEDED: "已完成",
    FAILED: "失败",
    CREATED: "已创建",
    ACCEPTED: "已接受",
    PAUSED: "已暂停",
    CANCELLED: "已取消",
  };
  return map[s] || s || "—";
}

function statePillClass(s) {
  switch (s) {
    case "SUCCEEDED":
    case "COMPLETED":
      return "pill-state pill-state-ok";
    case "RUNNING":
      return "pill-state pill-state-run";
    case "FAILED":
    case "REJECTED":
      return "pill-state pill-state-fail";
    case "CREATED":
    case "ACCEPTED":
      return "pill-state pill-state-idle";
    default:
      return "pill-state pill-state-muted";
  }
}

function statusClass(st) {
  if (st === "done") return "status-done";
  if (st === "running") return "status-running";
  if (st === "failed") return "status-failed";
  return "status-pending";
}

function escapeHtml(s) {
  return String(s)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;");
}

/** 去掉 API 遗留的 "1. " 前缀，避免与 &lt;ol&gt; 序号重复 */
function decisionListText(text) {
  return escapeHtml(String(text || "").replace(/^\d+\.\s*/, ""));
}

function prettyJson(obj) {
  if (obj === undefined || obj === null) return "—";
  try {
    return escapeHtml(JSON.stringify(obj, null, 2));
  } catch {
    return escapeHtml(String(obj));
  }
}

async function loadUpstream() {
  const pill = $("#upstream-pill");
  try {
    const data = await fetchJson("/v1/monitor/upstream");
    const up = data.upstream || {};
    const ok = Object.values(up).filter(Boolean).length;
    const total = Object.keys(up).length;
    pill.textContent = `上游 ${ok}/${total} 在线`;
    pill.className = "pill " + (ok >= 2 ? "pill-ok" : "pill-warn");
  } catch {
    pill.textContent = "上游不可用";
    pill.className = "pill pill-warn";
  }
}

async function loadTaskList() {
  const ul = $("#task-list");
  ul.innerHTML = '<li class="placeholder">加载中…</li>';
  try {
    const data = await fetchJson("/v1/monitor/tasks?limit=50");
    const items = (data.items || []).filter(
      (t) => t.task_id && !state.dismissedTaskIds.has(t.task_id)
    );
    if (!items.length) {
      ul.innerHTML =
        '<li class="placeholder">暂无任务 — 在上方提交目标，或执行 ./htwos.sh start 启动栈</li>';
      if (state.selectedTaskId) {
        state.selectedTaskId = null;
        if (!state.listCleared) {
          $("#main-panel").innerHTML =
            '<p class="placeholder empty-hero">没有可显示的任务。提交新任务或点击「清空列表」后等待 M0 同步。</p>';
        }
      }
      return;
    }
    ul.innerHTML = "";
    for (const t of items) {
      const li = document.createElement("li");
      li.className =
        "task-item ripple-host" +
        (t.task_id === state.selectedTaskId ? " active" : "");
      li.dataset.taskId = t.task_id;
      const goal =
        t.goal ||
        (t.input && t.input.content) ||
        (t.request && t.request.input && t.request.input.content) ||
        "";
      const failHint =
        t.failure && t.failure.code
          ? ` · ${t.failure.code}`
          : t.state === "FAILED"
            ? " · 失败"
            : "";
      li.innerHTML = `
        <div class="tid">${escapeHtml(t.task_id)}</div>
        <div class="goal">${escapeHtml(goal || "（无目标文本）")}</div>
        <span class="badge">${escapeHtml(stateBadge(t.state))}${escapeHtml(failHint)}</span>
      `;
      li.addEventListener("click", () => {
        state.listCleared = false;
        selectTask(t.task_id);
      });
      ul.appendChild(li);
    }
    if (
      state.selectedTaskId &&
      state.dismissedTaskIds.has(state.selectedTaskId)
    ) {
      state.selectedTaskId = null;
      $("#main-panel").innerHTML =
        '<p class="placeholder empty-hero">当前任务已从列表隐藏，请选择其他任务或提交新任务。</p>';
    }
    if (!state.selectedTaskId && items.length && !state.listCleared && !state.didInitialSelect) {
      state.didInitialSelect = true;
      selectTask(items[0].task_id);
    }
    bindRipples(ul);
  } catch (e) {
    ul.innerHTML = `<li class="placeholder">任务列表失败: ${e.message}</li>`;
  }
}

function renderDashboard(d) {
  const pct = Math.round((d.progress || 0) * 100);
  const fs = d.failure_summary;
  const failureBlock =
    fs && fs.code
      ? `<section class="panel panel-elevated failure-panel animate-in">
           <div class="panel-header"><div><h3>失败溯源</h3></div></div>
           <p><strong>${escapeHtml(fs.code_label || fs.code)}</strong>
           ${fs.phase_label ? ` · ${escapeHtml(fs.phase_label)}` : ""}</p>
           <p>步骤 <code>${escapeHtml(fs.failed_step_id || "—")}</code>
           · 技能 <code>${escapeHtml(fs.failed_skill_label || fs.failed_skill_id || "—")}</code></p>
           <p class="failure-detail">${escapeHtml(fs.detail_label || fs.detail || "")}</p>
         </section>`
      : "";

  const timelineRows = (d.timeline || [])
    .map(
      (row) => `
      <tr>
        <td>${row.order}</td>
        <td>${row.time_range}</td>
        <td>${row.title}${row.error_detail ? `<br/><span class="step-err">${row.error_detail}</span>` : ""}</td>
        <td class="${statusClass(row.status)}">${row.status_label || row.status}</td>
      </tr>`
    )
    .join("");

  const executedHistory = d.decisions?.executed_history || [];
  const pendingSeq = d.decisions?.robot_new_sequence || [];
  const exec = executedHistory
    .map((x) => `<li>${decisionListText(x.text)}</li>`)
    .join("");
  const pendingStart = executedHistory.length + 1;
  const pending = pendingSeq
    .map((x) => `<li>${decisionListText(x.text)}</li>`)
    .join("");

  const ip = d.intent_planning || {};
  const llmBadge = ip.llm_used
    ? '<span class="pill pill-ok">LLM</span>'
    : '<span class="pill pill-warn">规则/回退</span>';
  const replanNote =
    ip.replan && ip.replan_reason
      ? `<p class="muted">重规划 (replan) #${ip.replan_count || "?"}：${escapeHtml(ip.replan_reason)}</p>`
      : "";
  const llmSteps = (ip.plan_steps_llm || [])
    .map(
      (row) =>
        `<tr><td>${row.index}</td><td>${row.operational_label || row.note || row.skill_label || "—"}</td><td><code>${escapeHtml(row.skill_id)}</code></td><td class="muted">${escapeHtml(row.note || "—")}</td></tr>`
    )
    .join("");
  const tg = ip.task_graph || {};
  const graphRationale = tg.rationale
    ? `<p><strong>规划说明</strong>：${escapeHtml(tg.rationale)}</p>`
    : "";
  const stepCount = (d.timeline || []).length;
  const effectiveCount = (ip.plan_steps_effective || []).length;

  const intentPanel = `
    <section class="panel panel-elevated animate-in">
      <div class="panel-header">
        <div>
          <h3>意图理解 · 任务规划</h3>
          <p class="panel-header__desc">LLM 拆解与 Planner 生效步骤</p>
        </div>
        ${llmBadge}
      </div>
      ${replanNote}
      <div class="grid-2 intent-meta">
        <div>
          <p><strong>语义目标</strong>：${escapeHtml(ip.semantic_goal || "—")}</p>
          <p><strong>目标物体</strong>：${escapeHtml(ip.target || "—")} · <strong>位置</strong>：${escapeHtml(ip.location || "—")}</p>
          <p class="muted">引擎 ${escapeHtml(ip.engine || "—")} · 置信度 ${ip.confidence != null ? ip.confidence : "—"}</p>
        </div>
        <div>
          <p class="muted">graph_id: ${escapeHtml(tg.graph_id || "—")} · revision ${tg.graph_revision ?? "—"} · ${escapeHtml(tg.planner_version || "planner")}</p>
          ${graphRationale}
        </div>
      </div>
      <details class="json-details">
        <summary>LLM 拆解步骤 (plan_steps)</summary>
        <div class="table-wrap">
        <table>
          <thead><tr><th>#</th><th>具体操作</th><th>skill_id</th><th>LLM 备注</th></tr></thead>
          <tbody>${llmSteps || '<tr><td colspan="4">暂无 LLM plan_steps（可能为规则规划）</td></tr>'}</tbody>
        </table>
        </div>
      </details>
      <details class="json-details" open>
        <summary>Planner 生效步骤</summary>
        <div class="table-wrap">
        <table>
          <thead><tr><th>#</th><th>具体操作</th><th>step_id</th><th>依赖</th></tr></thead>
          <tbody>${(ip.plan_steps_effective || [])
            .map(
              (row) =>
                `<tr><td>${row.index}</td><td>${row.operational_label || row.skill_label || escapeHtml(row.skill_id)}</td><td><code>${escapeHtml(row.step_id)}</code></td><td>${escapeHtml((row.dependencies || []).join(", ") || "—")}</td></tr>`
            )
            .join("") || '<tr><td colspan="4">暂无</td></tr>'}</tbody>
        </table>
        </div>
      </details>
      <details class="json-details">
        <summary>LLM / Parser 原始 JSON (parsed)</summary>
        <pre class="json-block">${prettyJson(ip.parsed_json)}</pre>
      </details>
      <details class="json-details">
        <summary>任务图 steps（Planner 输出）</summary>
        <pre class="json-block">${prettyJson(tg.steps)}</pre>
      </details>
    </section>`;

  const skillCompRows = (d.skill_composition || [])
    .map((row) => {
      const caps = (row.capabilities || [])
        .map(
          (c) =>
            `<li><code>${escapeHtml(c.capability_id)}</code> — ${c.label || ""}${c.optional ? ' <span class="muted">(可选)</span>' : ""}</li>`
        )
        .join("");
      return `<tr>
        <td>${row.skill_label || row.skill_id}</td>
        <td><code>${escapeHtml(row.skill_id)}</code></td>
        <td>${row.manifest_found ? escapeHtml(row.display_name || "") : '<span class="step-err">manifest 未找到</span>'}</td>
        <td><ul class="cap-list">${caps || "<li>—</li>"}</ul></td>
      </tr>`;
    })
    .join("");
  const skillPanel = `
    <section class="panel panel-elevated animate-in">
      <div class="panel-header">
        <div>
          <h3>Skill → Capability 编排</h3>
          <p class="panel-header__desc">Registry manifest 能力组合</p>
        </div>
      </div>
      <div class="table-wrap">
      <table>
        <thead><tr><th>Skill</th><th>ID</th><th>显示名</th><th>required_capabilities</th></tr></thead>
        <tbody>${skillCompRows || '<tr><td colspan="4">暂无步骤</td></tr>'}</tbody>
      </table>
      </div>
    </section>`;

  const events = (d.event_log || [])
    .map((ev) => {
      const t = ev.occurred_at_ms
        ? new Date(ev.occurred_at_ms).toLocaleTimeString()
        : "—";
      const et = ev.event_type_label || ev.event_type || "—";
      const src = ev.source_label || ev.source || "—";
      const detail = ev.detail && ev.detail !== "—" ? ` · ${ev.detail}` : "";
      return `<tr><td>${t}</td><td>${et}</td><td>${src}${detail}</td></tr>`;
    })
    .join("");

  const goalText = escapeHtml((d.received && d.received.content) || "—");
  const updatedAt = d.updated_at ? new Date(d.updated_at).toLocaleString() : "—";

  $("#main-panel").innerHTML = `
    <div class="dashboard">
      <header class="dash-header animate-in">
        <div>
          <h1 class="dash-header__title">任务监控</h1>
          <p class="dash-header__sub">${escapeHtml(d.task_id)}</p>
          <div class="meta-chips">
            <span class="meta-chip">机器人 <strong>${escapeHtml(d.robot_id || "—")}</strong></span>
            <span class="meta-chip">trace <code>${escapeHtml(d.trace_id || "—")}</code></span>
            <span class="meta-chip">更新 ${escapeHtml(updatedAt)}</span>
          </div>
        </div>
        <div class="dash-header__actions">
          <span class="${statePillClass(d.state)}">${escapeHtml(stateBadge(d.state))}</span>
        </div>
      </header>

      <div class="kpi-row animate-in">
        <div class="kpi">
          <div class="kpi__label">进度</div>
          <div class="kpi__value kpi__value--accent">${pct}%</div>
        </div>
        <div class="kpi">
          <div class="kpi__label">执行步骤</div>
          <div class="kpi__value">${stepCount}</div>
        </div>
        <div class="kpi">
          <div class="kpi__label">规划步数</div>
          <div class="kpi__value">${effectiveCount || "—"}</div>
        </div>
        <div class="kpi">
          <div class="kpi__label">规划引擎</div>
          <div class="kpi__value kpi__value--ok" style="font-size:0.95rem">${ip.llm_used ? "LLM" : "规则"}</div>
        </div>
      </div>

      <section class="focus-card animate-in">
        <span class="focus-card__label">用户目标</span>
        <p class="focus-card__text">${goalText}</p>
      </section>

      ${failureBlock}

      <div class="progress-wrap animate-in">
        <div class="progress-label">
          <span>整体进度</span>
          <span>${pct}%</span>
        </div>
        <div class="progress-bar">
          <div class="progress-fill" style="width:${pct}%"></div>
        </div>
      </div>

      <section class="section-zone">
        <h2 class="section-zone__title">执行实况</h2>
        <section class="panel panel-elevated panel--primary animate-in">
          <div class="panel-header">
            <div>
              <h3>步骤时间线</h3>
              <p class="panel-header__desc">次序 · 起止时间 · 具体操作 · 状态</p>
            </div>
          </div>
          <div class="table-wrap">
          <table>
            <thead>
              <tr><th>次序</th><th>起止时间</th><th>步骤</th><th>状态</th></tr>
            </thead>
            <tbody>${timelineRows || '<tr><td colspan="4">暂无步骤</td></tr>'}</tbody>
          </table>
          </div>
        </section>

        <div class="grid-2">
          <section class="panel panel-elevated animate-in">
            <div class="panel-header">
              <div><h3>已执行决策</h3></div>
            </div>
            <ol class="decision-list">${exec || "<li>（尚无记录）</li>"}</ol>
          </section>
          <section class="panel panel-elevated animate-in">
            <div class="panel-header">
              <div><h3>待执行决策</h3></div>
            </div>
            <ol class="decision-list" start="${pendingStart}">
              ${pending || "<li>（待规划）</li>"}
            </ol>
          </section>
        </div>
      </section>

      <section class="section-zone">
        <h2 class="section-zone__title">规划与能力</h2>
        ${intentPanel}
        ${skillPanel}
      </section>

      <section class="section-zone">
        <h2 class="section-zone__title">事件日志</h2>
        <section class="panel panel-elevated animate-in">
          <div class="table-wrap">
          <table>
            <thead>
              <tr><th>时间</th><th>事件</th><th>来源 · 摘要</th></tr>
            </thead>
            <tbody>${events || '<tr><td colspan="3">暂无事件</td></tr>'}</tbody>
          </table>
          </div>
        </section>
      </section>
    </div>
  `;
  bindRipples($("#main-panel"));
}

async function loadDashboard() {
  if (!state.selectedTaskId) return;
  const url = `/v1/monitor/tasks/${encodeURIComponent(state.selectedTaskId)}/dashboard`;
  try {
    const d = await fetchJson(url);
    renderDashboard(d);
  } catch (e) {
    $("#main-panel").innerHTML = `<p class="placeholder">加载失败: ${e.message}</p>`;
  }
}

function selectTask(taskId) {
  state.selectedTaskId = taskId;
  document.querySelectorAll(".task-item").forEach((el) => {
    el.classList.toggle("active", el.dataset.taskId === taskId);
  });
  loadDashboard();
}

function scheduleRefresh() {
  if (state.timer) clearInterval(state.timer);
  if ($("#auto-refresh").checked) {
    state.timer = setInterval(() => {
      loadUpstream();
      loadTaskList();
      loadDashboard();
    }, 5000);
  }
}

$("#btn-refresh").addEventListener("click", () => {
  loadUpstream();
  loadTaskList();
  loadDashboard();
});

$("#btn-clear-list").addEventListener("click", () => {
  document.querySelectorAll(".task-item").forEach((el) => {
    const id = el.dataset.taskId;
    if (id) state.dismissedTaskIds.add(id);
  });
  saveDismissed();
  state.selectedTaskId = null;
  state.listCleared = true;
  state.didInitialSelect = true;
  $("#main-panel").innerHTML =
    '<p class="placeholder empty-hero">列表已清空（仅隐藏本页会话，刷新服务后仍会拉回 M0 历史）。提交新任务可继续调试。</p>';
  loadTaskList();
});

$("#task-submit").addEventListener("submit", async (ev) => {
  ev.preventDefault();
  const hint = $("#submit-hint");
  const goal = ($("#goal-input").value || "").trim();
  if (!goal) {
    hint.hidden = false;
    hint.className = "submit-hint err";
    hint.textContent = "请输入任务目标";
    return;
  }
  const trace = `cloud-${Date.now()}`;
  const body = {
    robot_id: "robot-001",
    source: {
      channel: "cloud_console",
      application: "CLOUD_UI",
      user_id: "cloud-user",
      auth_scope: ["app.task.create"],
    },
    input: { type: "text", content: goal, locale: "zh-CN" },
    constraints: {
      deadline_ms: 120000,
      max_retry: 1,
      safety_profile: "normal",
      allow_cloud: false,
    },
    priority: 100,
    idempotency_key: `cloud-ui-${trace}`,
  };
  hint.hidden = false;
  hint.className = "submit-hint";
  hint.textContent = "提交中…";
  $("#btn-submit").disabled = true;
  try {
    const r = await fetch("/v1/monitor/tasks", {
      method: "POST",
      headers: { "Content-Type": "application/json", "X-Trace-Id": trace },
      body: JSON.stringify(body),
    });
    const data = await r.json().catch(() => ({}));
    const detail = data.detail && typeof data.detail === "object" ? data.detail : {};
    const taskId =
      data.task_id || detail.task_id || (data.task && data.task.task_id);
    const errMsg =
      detail.error?.message ||
      detail.message ||
      (typeof data.detail === "string" ? data.detail : null) ||
      data.error?.message ||
      (data.success === false ? "上游未创建任务" : null);
    if ((!r.ok || data.success === false) && !taskId) {
      throw new Error(errMsg || `${r.status}`);
    }
    hint.className = "submit-hint ok";
    const taskState = data.state || data.status || data.detail?.state || "";
    const warn = data.warning || data.detail?.warning || "";
    if (taskId) {
      hint.textContent = taskState
        ? `已受理 ${taskId} · ${stateBadge(taskState)}`
        : `已受理 ${taskId}`;
      if (warn) {
        hint.textContent += ` — ${warn}`;
        hint.className = "submit-hint warn";
      }
    } else {
      throw new Error("响应缺少 task_id，任务可能未进入 Task 服务");
    }
    if (taskId) {
      state.dismissedTaskIds.delete(taskId);
      saveDismissed();
      state.listCleared = false;
      state.selectedTaskId = taskId;
      await loadTaskList();
      await loadDashboard();
    }
  } catch (e) {
    hint.className = "submit-hint err";
    hint.textContent = `提交失败: ${e.message}`;
  } finally {
    $("#btn-submit").disabled = false;
  }
});

$("#auto-refresh").addEventListener("change", scheduleRefresh);

function spawnRipple(el, ev) {
  if (!el || !el.classList.contains("ripple-host")) return;
  const rect = el.getBoundingClientRect();
  const size = Math.max(rect.width, rect.height) * 1.8;
  const x = (ev.clientX || rect.left + rect.width / 2) - rect.left - size / 2;
  const y = (ev.clientY || rect.top + rect.height / 2) - rect.top - size / 2;
  const rip = document.createElement("span");
  rip.className = "ripple";
  rip.style.width = rip.style.height = `${size}px`;
  rip.style.left = `${x}px`;
  rip.style.top = `${y}px`;
  el.appendChild(rip);
  rip.addEventListener("animationend", () => rip.remove());
}

function bindRipples(root) {
  const scope = root || document;
  scope.querySelectorAll(".ripple-host").forEach((el) => {
    if (el.dataset.rippleBound) return;
    el.dataset.rippleBound = "1";
    el.addEventListener("pointerdown", (ev) => spawnRipple(el, ev));
  });
}

function initCursorGlow() {
  const glow = $("#cursor-glow");
  if (!glow) return;
  let raf = 0;
  document.addEventListener("pointermove", (ev) => {
    if (raf) return;
    raf = requestAnimationFrame(() => {
      glow.style.transform = `translate(${ev.clientX - 140}px, ${ev.clientY - 140}px)`;
      raf = 0;
    });
  });
}

async function boot() {
  loadDismissed();
  initCursorGlow();
  bindRipples(document.body);
  await loadUpstream();
  await loadTaskList();
  scheduleRefresh();
}

boot();