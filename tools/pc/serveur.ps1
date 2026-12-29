# Installateur PokeTama sur ce PC : sert le dossier "web" uniquement en local.
# Rien n'est publie : l'adresse localhost n'existe que sur cet ordinateur.
param([switch]$SansNavigateur)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot 'web'))
$types = @{ '.html'='text/html; charset=utf-8'; '.js'='text/javascript; charset=utf-8'; '.css'='text/css; charset=utf-8'
            '.json'='application/json'; '.png'='image/png'; '.svg'='image/svg+xml'; '.webp'='image/webp'; '.jpg'='image/jpeg'
            '.glb'='model/gltf-binary'; '.wasm'='application/wasm' }
$listener = $null
foreach ($port in 8766..8775) {
  $try = New-Object Net.HttpListener
  $try.Prefixes.Add("http://localhost:$port/")
  try { $try.Start(); $listener = $try; break } catch { }
}
if (-not $listener) { Write-Host 'Impossible de demarrer l''installateur : redemarre le PC puis reessaie.'; exit 1 }
$url = "http://localhost:$port/"
Write-Host ''
Write-Host '  POKETAMA - INSTALLATEUR PRIVE'
Write-Host "  Page ouverte : $url"
Write-Host '  Laisse cette fenetre ouverte pendant toute l''installation.'
Write-Host '  Ferme-la quand tu as fini.'
Write-Host ''
if (-not $SansNavigateur) {
  # Le branchement USB demande Chrome ou Edge.
  $opened = $false
  foreach ($nav in 'chrome', 'msedge') {
    try { Start-Process $nav $url; $opened = $true; break } catch { }
  }
  if (-not $opened) { Write-Host "  Ouvre Chrome ou Edge et va sur $url" }
}
while ($listener.IsListening) {
  $ctx = $listener.GetContext()
  $res = $ctx.Response
  try {
    $name = [Uri]::UnescapeDataString($ctx.Request.Url.AbsolutePath).TrimStart('/')
    if ($name -eq '' -or $name.EndsWith('/')) { $name += 'index.html' }
    $file = [IO.Path]::GetFullPath((Join-Path $root $name))
    $res.Headers.Add('Cache-Control', 'no-store')
    if ($file.StartsWith($root + [IO.Path]::DirectorySeparatorChar) -and [IO.File]::Exists($file)) {
      $type = $types[[IO.Path]::GetExtension($file).ToLower()]
      if (-not $type) { $type = 'application/octet-stream' }
      $res.ContentType = $type
      $in = [IO.File]::OpenRead($file)
      try {
        $res.ContentLength64 = $in.Length
        if ($ctx.Request.HttpMethod -ne 'HEAD') { $in.CopyTo($res.OutputStream, 1048576) }
      } finally { $in.Close() }
    } else { $res.StatusCode = 404 }
  } catch { }
  try { $res.Close() } catch { }
}
