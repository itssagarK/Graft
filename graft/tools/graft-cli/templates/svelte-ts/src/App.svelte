<script lang="ts">
  import { onMount } from 'svelte';

  let osInfo: any = null;

  onMount(async () => {
    if ((window as any).graft) {
      const graft = (window as any).graft;
      try {
        const platform = await graft.os.getPlatform();
        const arch = await graft.os.getArch();
        const hostname = await graft.os.getHostname();
        osInfo = { platform, arch, hostname };
      } catch (e) {
        console.error("Failed to fetch OS info", e);
      }
    }
  });
</script>

<main style="padding: 2rem;">
  <h1>Graft + Svelte</h1>
  <div class="card" style="background: #1e293b; padding: 1.5rem; border-radius: 8px; border: 1px solid #ff3e00;">
    <p>Build blazing fast Svelte apps with a native C++ core.</p>

    {#if osInfo}
      <div style="margin-top: 1rem; text-align: left;">
        <h3>System Information</h3>
        <ul>
          <li><strong>Platform:</strong> {osInfo.platform}</li>
          <li><strong>Architecture:</strong> {osInfo.arch}</li>
          <li><strong>Hostname:</strong> {osInfo.hostname}</li>
        </ul>
      </div>
    {:else}
      <p style="color: #94a3b8;">Native bridge not detected.</p>
    {/if}
  </div>
</main>
