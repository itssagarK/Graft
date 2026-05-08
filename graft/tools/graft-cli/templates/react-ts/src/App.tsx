import { useState, useEffect } from 'react'

function App() {
  const [osInfo, setOsInfo] = useState<any>(null)

  useEffect(() => {
    // Check if running in Graft
    if ((window as any).graft) {
      const graft = (window as any).graft;
      
      const fetchInfo = async () => {
        try {
          const platform = await graft.os.getPlatform();
          const arch = await graft.os.getArch();
          const hostname = await graft.os.getHostname();
          setOsInfo({ platform, arch, hostname });
        } catch (e) {
          console.error("Failed to fetch OS info", e);
        }
      };

      fetchInfo();
    }
  }, [])

  return (
    <div style={{ padding: '2rem' }}>
      <h1>Graft + React</h1>
      <div className="card" style={{ 
        background: '#1a1a1a', 
        padding: '1.5rem', 
        borderRadius: '8px',
        border: '1px solid #646cff'
      }}>
        <p>
          Edit <code>src/App.tsx</code> and save to test HMR
        </p>
        
        {osInfo ? (
          <div style={{ marginTop: '1rem', textAlign: 'left' }}>
            <h3>System Information (Native Bridge)</h3>
            <ul>
              <li><strong>Platform:</strong> {osInfo.platform}</li>
              <li><strong>Architecture:</strong> {osInfo.arch}</li>
              <li><strong>Hostname:</strong> {osInfo.hostname}</li>
            </ul>
          </div>
        ) : (
          <p style={{ color: '#888' }}>
            Native bridge not detected. Run inside Graft to see system info.
          </p>
        )}
      </div>
    </div>
  )
}

export default App
