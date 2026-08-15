<script lang="ts">
  import '../app.css';
  import favicon from '$lib/assets/favicon.svg';
  import { t } from '$lib/i18n.svelte';
  import { onMount } from 'svelte';

  let { children } = $props();
  // PWA mode is controlled by the GAPA_PWA CMake option (default OFF)
  const gapaPwa = import.meta.env.GAPA_PWA === 'ON';
  let loading = $state(true);
  let failed = $state(false);
  let showClickOpen = $state(false);

  async function checkServer(): Promise<boolean> {
    try { const r = await fetch('/api/displays'); return r.ok; } catch (_) { return false; }
  }

  onMount(async () => {
    if (gapaPwa && 'serviceWorker' in navigator) {
      navigator.serviceWorker.register('/sw.js', { scope: '/' });
    }

    // Fast path: server already running
    if (await checkServer()) { loading = false; return; }

    // Trigger URI scheme — browser shows native "Open" dialog
    window.location.href = 'gapanext://open';

    // Show "Click Open" after a brief moment
    setTimeout(() => { showClickOpen = true; }, 600);

    // Poll until server responds
    for (let i = 0; i < 30; i++) {
      await new Promise(r => setTimeout(r, 1000));
      if (await checkServer()) { loading = false; return; }
    }

    failed = true;
  });

  function retry() {
    failed = false;
    showClickOpen = false;
    window.location.href = 'gapanext://open';
    setTimeout(() => { showClickOpen = true; }, 600);
    (async () => {
      for (let i = 0; i < 30; i++) {
        await new Promise(r => setTimeout(r, 1000));
        if (await checkServer()) { loading = false; return; }
      }
      failed = true;
    })();
  }
</script>

<svelte:head>
  <title>Gamma Pannel NEXT</title>
  <link rel="icon" href={favicon} />
  <meta name="description" content="Per-display gamma ramp calibration and hotkey switcher" />
  {#if gapaPwa}
    <link rel="manifest" href="/manifest.json" />
    <link rel="apple-touch-icon" href="/apple-touch-icon.png" />
  {/if}
</svelte:head>

{#if loading}
  <div class="launch-screen">
    <img src={favicon} alt="" width="72" height="72" />
    <p class="launch-msg">
      {#if failed}
        {t('launch_failed')}
        <a class="launch-retry" href="gapanext://open" onclick={(e) => { e.preventDefault(); retry(); }}>{t('launch_retry')}</a>
      {:else}
        {showClickOpen ? t('launch_click_open') : t('launch_starting')}
      {/if}
    </p>
    {#if !failed}
      <div class="launch-dots"><span></span><span></span><span></span></div>
    {/if}
  </div>
{:else}
  {@render children()}
{/if}

<style>
  .launch-screen {
    position: fixed; inset: 0;
    display: flex; flex-direction: column;
    align-items: center; justify-content: center;
    gap: 20px;
    background: #0c1014;
    z-index: 9999;
  }
  .launch-msg {
    font-size: 13px; color: #64748b; text-align: center; max-width: 260px;
  }
  .launch-retry {
    display: inline-block; margin-top: 8px;
    color: #00d4ff; cursor: pointer; text-decoration: none; font-weight: 600;
  }
  .launch-retry:hover { text-decoration: underline; }
  .launch-dots span {
    display: inline-block;
    width: 8px; height: 8px; margin: 0 4px;
    background: #00d4ff; border-radius: 50%;
    animation: dot 1.2s ease-in-out infinite;
  }
  .launch-dots span:nth-child(2) { animation-delay: 0.2s; }
  .launch-dots span:nth-child(3) { animation-delay: 0.4s; }
  @keyframes dot {
    0%, 80%, 100% { opacity: 0.3; transform: scale(0.7); }
    40% { opacity: 1; transform: scale(1); }
  }
</style>
