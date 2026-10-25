# tools/generate_sounds.ps1
# Generates high-quality 44.1 kHz 16-bit mono PCM WAV audio files for the Phase 11 sound manifest.
param(
    [string]$OutDir = (Join-Path $PSScriptRoot "..\assets\sounds")
)

$ErrorActionPreference = "Stop"
$OutDir = [System.IO.Path]::GetFullPath($OutDir)
if (-not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
}

Write-Host "Synthesizing Phase 11 sound assets into $OutDir"

function Write-WavFile([string]$path, [float[]]$samples, [int]$sampleRate = 44100) {
    $fs = [System.IO.File]::Create($path)
    $bw = [System.IO.BinaryWriter]::new($fs)
    try {
        $numSamples = $samples.Length
        $dataSize = $numSamples * 2
        $fileSize = 36 + $dataSize

        # RIFF header
        $bw.Write([System.Text.Encoding]::ASCII.GetBytes("RIFF"))
        $bw.Write([uint32]$fileSize)
        $bw.Write([System.Text.Encoding]::ASCII.GetBytes("WAVE"))

        # fmt chunk
        $bw.Write([System.Text.Encoding]::ASCII.GetBytes("fmt "))
        $bw.Write([uint32]16)
        $bw.Write([uint16]1)            # PCM
        $bw.Write([uint16]1)            # Mono
        $bw.Write([uint32]$sampleRate)
        $byteRate = $sampleRate * 2
        $bw.Write([uint32]$byteRate)
        $bw.Write([uint16]2)            # Block align
        $bw.Write([uint16]16)           # Bits per sample

        # data chunk
        $bw.Write([System.Text.Encoding]::ASCII.GetBytes("data"))
        $bw.Write([uint32]$dataSize)

        for ($i = 0; $i -lt $numSamples; $i++) {
            $s = [Math]::Max(-1.0, [Math]::Min(1.0, $samples[$i]))
            $val = [int16]($s * 32767.0)
            $bw.Write($val)
        }
    } finally {
        $bw.Close()
        $fs.Close()
    }
    Write-Host "  -> Generated: $([System.IO.Path]::GetFileName($path)) ($($samples.Length) samples, $([Math]::Round($samples.Length/$sampleRate, 2))s)"
}

$sampleRate = 44100
$twoPi = 2.0 * [Math]::PI

# 1. beep_backup: 1.0s loop, classic industrial reverse beeper (~1000 Hz, 0.25s on / 0.25s off)
$samples1 = New-Object float[] ($sampleRate * 1)
for ($i = 0; $i -lt $samples1.Length; $i++) {
    $t = $i / $sampleRate
    $phaseInSec = $t % 0.5
    if ($phaseInSec -lt 0.25) {
        $env = 1.0
        if ($phaseInSec -lt 0.01) { $env = $phaseInSec / 0.01 }
        elseif ($phaseInSec -gt 0.24) { $env = (0.25 - $phaseInSec) / 0.01 }
        $samples1[$i] = [Math]::Sin($twoPi * 1050.0 * $t) * 0.75 * $env
    } else {
        $samples1[$i] = 0.0
    }
}
Write-WavFile (Join-Path $OutDir "beep_backup.wav") $samples1 $sampleRate

# 2. motor_hum: 1.0s seamless loop, traction motor hum with harmonics
$samples2 = New-Object float[] ($sampleRate * 1)
for ($i = 0; $i -lt $samples2.Length; $i++) {
    $t = $i / $sampleRate
    $s = 0.50 * [Math]::Sin($twoPi * 120.0 * $t) +
         0.25 * [Math]::Sin($twoPi * 240.0 * $t) +
         0.12 * [Math]::Sin($twoPi * 360.0 * $t) +
         0.06 * [Math]::Sin($twoPi * 480.0 * $t)
    $samples2[$i] = $s * 0.70
}
Write-WavFile (Join-Path $OutDir "motor_hum.wav") $samples2 $sampleRate

# 3. lift_whir: 1.0s seamless loop, electric actuator/hydraulic pitch modulated
$samples3 = New-Object float[] ($sampleRate * 1)
for ($i = 0; $i -lt $samples3.Length; $i++) {
    $t = $i / $sampleRate
    $mod = [Math]::Sin($twoPi * 25.0 * $t) * 20.0
    $s = 0.55 * [Math]::Sin($twoPi * (420.0 + $mod) * $t) +
         0.20 * [Math]::Sin($twoPi * 840.0 * $t) +
         0.10 * [Math]::Sin($twoPi * 1260.0 * $t)
    $samples3[$i] = $s * 0.65
}
Write-WavFile (Join-Path $OutDir "lift_whir.wav") $samples3 $sampleRate

# 4. pick_click: 0.18s one-shot, metallic latch solenoid click
$samples4 = New-Object float[] ([int]($sampleRate * 0.18))
$rng = [System.Random]::new(1234)
for ($i = 0; $i -lt $samples4.Length; $i++) {
    $t = $i / $sampleRate
    $env = [Math]::Exp(-$t * 38.0)
    $noise = ($rng.NextDouble() * 2.0 - 1.0) * [Math]::Exp(-$t * 120.0)
    $s = (0.65 * [Math]::Sin($twoPi * 1450.0 * $t) +
          0.35 * [Math]::Sin($twoPi * 2200.0 * $t) +
          0.40 * $noise) * $env
    $samples4[$i] = $s * 0.85
}
Write-WavFile (Join-Path $OutDir "pick_click.wav") $samples4 $sampleRate

# 5. box_thud: 0.35s one-shot, deep cardboard package drop impact
$samples5 = New-Object float[] ([int]($sampleRate * 0.35))
for ($i = 0; $i -lt $samples5.Length; $i++) {
    $t = $i / $sampleRate
    $env = [Math]::Exp(-$t * 16.0)
    $freq = 95.0 * [Math]::Exp(-$t * 8.0) + 40.0
    $s = [Math]::Sin($twoPi * $freq * $t) * $env
    if ($t -lt 0.03) {
        $s += ($rng.NextDouble() * 2.0 - 1.0) * (0.03 - $t) / 0.03 * 0.5
    }
    $samples5[$i] = $s * 0.90
}
Write-WavFile (Join-Path $OutDir "box_thud.wav") $samples5 $sampleRate

# 6. charge_hum: 1.0s seamless loop, electrical transformer hum
$samples6 = New-Object float[] ($sampleRate * 1)
for ($i = 0; $i -lt $samples6.Length; $i++) {
    $t = $i / $sampleRate
    $s = 0.50 * [Math]::Sin($twoPi * 60.0 * $t) +
         0.35 * [Math]::Sin($twoPi * 120.0 * $t) +
         0.15 * [Math]::Sin($twoPi * 180.0 * $t) +
         0.10 * [Math]::Sin($twoPi * 300.0 * $t)
    $samples6[$i] = $s * 0.70
}
Write-WavFile (Join-Path $OutDir "charge_hum.wav") $samples6 $sampleRate

# 7. alarm_siren: 2.0s seamless loop, industrial emergency siren wailing 600Hz to 1100Hz
$samples7 = New-Object float[] ($sampleRate * 2)
for ($i = 0; $i -lt $samples7.Length; $i++) {
    $t = $i / $sampleRate
    # smooth sinusoidal modulation over 2 seconds
    $mod = 0.5 * (1.0 - [Math]::Cos($twoPi * 0.5 * $t))
    $freq = 580.0 + $mod * 520.0
    $s = 0.75 * [Math]::Sin($twoPi * $freq * $t) +
         0.20 * [Math]::Sin($twoPi * ($freq * 2.0) * $t)
    $samples7[$i] = $s * 0.80
}
Write-WavFile (Join-Path $OutDir "alarm_siren.wav") $samples7 $sampleRate

# 8. conveyor_loop: 1.0s seamless loop, motorized roller belt rumble
$samples8 = New-Object float[] ($sampleRate * 1)
for ($i = 0; $i -lt $samples8.Length; $i++) {
    $t = $i / $sampleRate
    $s = 0.40 * [Math]::Sin($twoPi * 92.0 * $t) +
         0.30 * [Math]::Sin($twoPi * 184.0 * $t) +
         0.15 * ($rng.NextDouble() * 2.0 - 1.0)
    $samples8[$i] = $s * 0.60
}
Write-WavFile (Join-Path $OutDir "conveyor_loop.wav") $samples8 $sampleRate

# 9. ambient_hum: 2.0s seamless loop, quiet HVAC airflow background tone
$samples9 = New-Object float[] ($sampleRate * 2)
for ($i = 0; $i -lt $samples9.Length; $i++) {
    $t = $i / $sampleRate
    $s = 0.35 * [Math]::Sin($twoPi * 68.0 * $t) +
         0.25 * [Math]::Sin($twoPi * 102.0 * $t) +
         0.08 * ($rng.NextDouble() * 2.0 - 1.0)
    $samples9[$i] = $s * 0.35
}
Write-WavFile (Join-Path $OutDir "ambient_hum.wav") $samples9 $sampleRate

# 10. ui_click: 0.08s one-shot, crisp UI button blip
$samples10 = New-Object float[] ([int]($sampleRate * 0.08))
for ($i = 0; $i -lt $samples10.Length; $i++) {
    $t = $i / $sampleRate
    $env = [Math]::Exp(-$t * 80.0)
    $s = [Math]::Sin($twoPi * 2200.0 * $t) * $env
    $samples10[$i] = $s * 0.80
}
Write-WavFile (Join-Path $OutDir "ui_click.wav") $samples10 $sampleRate

Write-Host "All 10 sound assets generated successfully."
