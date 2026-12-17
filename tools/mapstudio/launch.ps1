$ErrorActionPreference='Stop'
$url='http://127.0.0.1:43884'
function Test-Studio {
 try {return (Invoke-WebRequest -UseBasicParsing -Uri $url -TimeoutSec 2).Content.Contains('Map Studio')}catch{return $false}
}
if (!(Test-Studio)){
 $node=Join-Path $PSScriptRoot "node.exe"
 if (!(Test-Path $node)){$node=(Get-Command node.exe -ErrorAction SilentlyContinue).Source}
 if (!$node){
  $node=Get-AppxPackage 'OpenAI.Codex*' | ForEach-Object {Join-Path $_.InstallLocation 'dependencies\node\bin\node.exe'} | Where-Object {Test-Path $_} | Select-Object -Last 1
 }
 if (!$node){throw 'Install Node.js 20 or newer to run Map Studio.'}
 $server=Start-Process -WindowStyle Hidden -FilePath $node -ArgumentList 'server.js' -WorkingDirectory $PSScriptRoot -PassThru
 Start-Sleep -Milliseconds 650
 if (!(Test-Studio)){throw 'Map Studio could not start on port 43884.'}
}
Start-Process $url
if ($server){
 Write-Host 'Map Studio is running. Press Enter here to stop the server.'
 Read-Host
 if (!$server.HasExited){$server.Kill()}
}



