<script setup lang="ts">
import { ref, onMounted } from 'vue'

const osInfo = ref<any>(null)

onMounted(async () => {
  if ((window as any).graft) {
    const graft = (window as any).graft;
    try {
      const platform = await graft.os.getPlatform();
      const arch = await graft.os.getArch();
      const hostname = await graft.os.getHostname();
      osInfo.value = { platform, arch, hostname };
    } catch (e) {
      console.error("Failed to fetch OS info", e);
    }
  }
})
</script>

<template>
  <div style="padding: 2rem;">
    <h1>Graft + Vue</h1>
    <div class="card" style="background: #242424; padding: 1.5rem; border-radius: 8px; border: 1px solid #42b883;">
      <p>Enjoy high-performance Vue apps with native C++ power.</p>
      
      <div v-if="osInfo" style="margin-top: 1rem; text-align: left;">
        <h3>System Information</h3>
        <ul>
          <li><strong>Platform:</strong> {{ osInfo.platform }}</li>
          <li><strong>Architecture:</strong> {{ osInfo.arch }}</li>
          <li><strong>Hostname:</strong> {{ osInfo.hostname }}</li>
        </ul>
      </div>
      <p v-else style="color: #888;">
        Native bridge not detected.
      </p>
    </div>
  </div>
</template>
