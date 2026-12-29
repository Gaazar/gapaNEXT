<script lang="ts">
  import { onMount } from 'svelte';
  import { fetchForegroundRule, listWindows, saveForegroundRule } from '$lib/api';
  import { t } from '$lib/i18n.svelte';
  import { store } from '$lib/state.svelte';
  import type { ForegroundRule, WindowTarget } from '$lib/types';

  let rule = $state<ForegroundRule | null>(null);
  let windows = $state<WindowTarget[]>([]);
  let loadError = $state(false);
  let windowsError = $state(false);
  let saving = $state(false);
  let message = $state('');
  const valid = $derived(rule && (!rule.enabled || (
    (rule.process.trim() || rule.title.trim()) && store.presets.includes(rule.preset) &&
    rule.display <= store.displays.length
  )));

  async function refreshWindows() {
    windowsError = false;
    try {
      windows = await listWindows();
    } catch {
      windowsError = true;
    }
  }

  onMount(() => {
    fetchForegroundRule().then(data => {
      rule = data;
      refreshWindows();
    }).catch(() => { loadError = true; });
  });

  function pickWindow(select: HTMLSelectElement) {
    const target = windows[select.selectedIndex - 1];
    if (rule && target) {
      rule.process = target.process;
      rule.title = target.title;
    }
    select.selectedIndex = 0;
  }

  async function save(event: SubmitEvent) {
    event.preventDefault();
    if (!rule || !valid || saving) return;
    rule.process = rule.process.trim();
    rule.title = rule.title.trim();
    saving = true;
    try {
      const { ok } = await saveForegroundRule(rule);
      message = ok ? (rule.enabled ? 'foreground_saved' : 'foreground_off') : 'save_failed';
    } catch {
      message = 'save_failed';
    } finally {
      saving = false;
    }
  }
</script>

{#if loadError}
  <p role="alert">{t('foreground_error')}</p>
{:else if rule}
  <form onsubmit={save} oninput={() => message = ''}>
    <fieldset disabled={saving}>
      <label class="row enable">
        <input type="checkbox" bind:checked={rule.enabled} />
        {t('foreground_enable')}
      </label>
      <p>{t('foreground_hint')}</p>
      <div class="row">
        <select aria-label={t('pick_window')} onchange={e => pickWindow(e.currentTarget)}>
          <option value="" disabled selected>{t('pick_window')}</option>
          {#each windows as win, i (i)}
            <option value={i}>{win.process ? `${win.process} — ` : ''}{win.title}</option>
          {/each}
        </select>
        <button type="button" class="btn btn-save btn-sm" onclick={refreshWindows}>{t('refresh')}</button>
      </div>
      {#if windowsError}<p role="alert">{t('windows_error')}</p>{/if}
      <label>{t('process_name')}
        <input type="text" bind:value={rule.process} placeholder="game.exe" maxlength="255" />
      </label>
      <label>{t('title_contains')}
        <input type="text" bind:value={rule.title} maxlength="1024" />
      </label>
      <p>{t('target_hint')}</p>
      <label>{t('apply_preset')}
        <select bind:value={rule.preset}>
          <option value="">{store.presets.length ? t('select_preset') : t('no_presets')}</option>
          {#if rule.preset && !store.presets.includes(rule.preset)}
            <option disabled value={rule.preset}>{rule.preset} ({t('unavailable')})</option>
          {/if}
          {#each store.presets as preset (preset)}
            <option value={preset}>{preset}</option>
          {/each}
        </select>
      </label>
      <label>{t('display')}
        <select bind:value={rule.display}>
          <option value={0}>{t('all_displays')}</option>
          {#if rule.display > store.displays.length}
            <option disabled value={rule.display}>{rule.display} ({t('unavailable')})</option>
          {/if}
          {#each store.displays as display, i (i)}
            <option value={i + 1}>{i + 1}. {display.name}{display.serial ? ` (${display.serial})` : ''}</option>
          {/each}
        </select>
      </label>
      <div class="row">
        <button class="btn btn-apply" disabled={!valid}>{t('save')}</button>
        <span role="status" class="status" class:ok={message !== 'save_failed'} class:err={message === 'save_failed'}>
          {message ? t(message) : ''}
        </span>
      </div>
    </fieldset>
  </form>
{:else}
  <p>{t('loading')}</p>
{/if}

<style>
  form { overflow-y: auto; font-size: 13px; }
  fieldset { border: 0; max-width: 520px; min-width: 0; display: grid; gap: 14px; padding: 8px 2px; }
  label:not(.enable) { display: grid; gap: 5px; min-width: 0; }
  .enable { color: #00d4ff; font-weight: 600; accent-color: #00d4ff; }
  p { color: #94a3b8; line-height: 1.6; font-size: 12px; }
  select { min-width: 0; flex: 1; }
  button:disabled { opacity: 0.45; cursor: not-allowed; }
</style>
