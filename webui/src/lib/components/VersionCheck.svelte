<script lang="ts">
  import { t } from '$lib/i18n.svelte';
  import { fetchLocalVersion, fetchRemoteVersion } from '$lib/api';
  import type { RemoteVersion } from '$lib/types';
  import { onMount } from 'svelte';

  let updateInfo = $state<RemoteVersion | null>(null);

  function cmpVersions(a: string, b: string): number {
    const pa = a.split('.').map(Number);
    const pb = b.split('.').map(Number);
    for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
      const va = pa[i] || 0;
      const vb = pb[i] || 0;
      if (va !== vb) return va - vb;
    }
    return 0;
  }

  onMount(async () => {
    try {
      const [localVer, remote] = await Promise.all([
        fetchLocalVersion(),
        fetchRemoteVersion(),
      ]);
      if (remote && remote.latest && cmpVersions(localVer, remote.latest) < 0) {
        updateInfo = remote;
      }
    } catch (_) {
      // Silently fail — version check is non-critical
    }
  });
</script>

{#if updateInfo}
  <div class="update-bar">
    <span class="update-text">
      {t('update_available')}: <strong>{updateInfo.latest}</strong>
    </span>
    <a class="update-link"
      href={updateInfo.url || 'https://gapa.50to.me/'}
      target="_blank" rel="noopener">{t('update_download')}</a>
  </div>
{/if}

<style>
  .update-bar {
    display: flex; align-items: center; justify-content: space-between;
    padding: 8px 12px;
    background: #1a2838;
    border: 1px solid #1e293b;
    border-radius: 6px;
    font-size: 11px;
    margin-top: auto;
  }
  .update-text {
    color: #64748b;
  }
  .update-text strong {
    color: #4ade80;
  }
  .update-link {
    padding: 3px 10px;
    background: #00d4ff;
    color: #0c1014;
    text-decoration: none;
    border-radius: 4px;
    font-weight: 600;
    font-size: 10px;
  }
  .update-link:hover { background: #33ddff; }
</style>
