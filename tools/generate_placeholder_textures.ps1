# tools/generate_placeholder_textures.ps1
# Generates the Phase 2 placeholder texture set. These are deliberately simple,
# tileable stand-ins for final art; filenames and power-of-two sizes match the
# manifest in build-plan.md section 10. Run from the repository root:
#   powershell -ExecutionPolicy Bypass -File tools/generate_placeholder_textures.ps1
param(
    [string]$OutDir = (Join-Path $PSScriptRoot "..\assets\textures")
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$OutDir = [System.IO.Path]::GetFullPath($OutDir)
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
Write-Host "Writing placeholder textures to $OutDir"

function New-Color([int]$a, [int]$r, [int]$g, [int]$b) {
    return [System.Drawing.Color]::FromArgb($a, $r, $g, $b)
}

function New-Brush([int]$a, [int]$r, [int]$g, [int]$b) {
    return [System.Drawing.SolidBrush]::new((New-Color $a $r $g $b))
}

function New-Pen([int]$a, [int]$r, [int]$g, [int]$b, [float]$width) {
    return [System.Drawing.Pen]::new((New-Color $a $r $g $b), $width)
}

function Save-Texture($bitmap, [string]$name) {
    $path = Join-Path $OutDir $name
    $bitmap.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    Write-Host "  $name"
}

# ---------------------------------------------------------------------------
# floor_concrete (1024): grey speckled concrete with expansion joints.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(1024, 1024)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((New-Color 255 112 114 116))
$rng = [System.Random]::new(1234)
for ($i = 0; $i -lt 9000; $i++) {
    $x = $rng.Next(0, 1024)
    $y = $rng.Next(0, 1024)
    $s = $rng.Next(1, 4)
    $v = $rng.Next(76, 164)
    $a = $rng.Next(18, 64)
    $brush = New-Brush $a $v $v $v
    $g.FillEllipse($brush, $x, $y, $s, $s)
    $brush.Dispose()
}
for ($i = 0; $i -lt 24; $i++) {
    $x = $rng.Next(0, 1024)
    $y = $rng.Next(0, 1024)
    $w = $rng.Next(40, 180)
    $h = $rng.Next(30, 120)
    $brush = New-Brush ($rng.Next(8, 24)) 30 31 32
    $g.FillEllipse($brush, $x, $y, $w, $h)
    $brush.Dispose()
}
$pen = New-Pen 85 48 49 51 2.0
for ($x = 256; $x -lt 1024; $x += 256) { $g.DrawLine($pen, $x, 0, $x, 1024) }
for ($y = 256; $y -lt 1024; $y += 256) { $g.DrawLine($pen, 0, $y, 1024, $y) }
$pen.Dispose()
$g.Dispose()
Save-Texture $bmp "floor_concrete.png"

# ---------------------------------------------------------------------------
# floor_lane (512): transparent alpha decal with a dashed yellow lane line.
# The line runs along U (the strip length) and sits at V = 0.5, so the same
# texture works for lanes drawn along X or Z when the strip helper picks the
# perpendicular axis.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear([System.Drawing.Color]::Transparent)
$yellow = New-Brush 255 224 182 34
for ($x = 0; $x -lt 512; $x += 128) {
    $g.FillRectangle($yellow, $x, 192, 80, 128)
}
$yellow.Dispose()
$white = New-Brush 200 218 220 220
$g.FillRectangle($white, 0, 48, 512, 16)
$g.FillRectangle($white, 0, 448, 512, 16)
$white.Dispose()
$g.Dispose()
Save-Texture $bmp "floor_lane.png"

# ---------------------------------------------------------------------------
# floor_hazard (512): seamless 45-degree yellow/black hazard stripes.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 24 24 24))
$yellow = New-Brush 255 232 184 28
for ($i = -512; $i -lt 1024; $i += 64) {
    $points = [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new($i, 0),
        [System.Drawing.Point]::new($i + 32, 0),
        [System.Drawing.Point]::new($i + 32 + 512, 512),
        [System.Drawing.Point]::new($i + 512, 512)
    )
    $g.FillPolygon($yellow, $points)
}
$yellow.Dispose()
$g.Dispose()
Save-Texture $bmp "floor_hazard.png"

# ---------------------------------------------------------------------------
# floor_grime (512): transparent alpha decal with oil stains and dirt.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
$rng = [System.Random]::new(77)
for ($i = 0; $i -lt 2600; $i++) {
    $x = $rng.Next(0, 512); $y = $rng.Next(0, 512)
    $w = $rng.Next(4, 42); $h = $rng.Next(3, 30)
    $r = $rng.Next(30, 80); $gg = $rng.Next(26, 64); $b = $rng.Next(18, 46)
    $brush = New-Brush ($rng.Next(10, 46)) $r $gg $b
    $g.FillEllipse($brush, $x, $y, $w, $h)
    $brush.Dispose()
}
$puddle = New-Brush 70 24 22 18
$g.FillEllipse($puddle, 120, 180, 280, 150)
$puddle.Dispose()
$pen = New-Pen 45 160 150 132 2.0
for ($i = 0; $i -lt 30; $i++) {
    $x = $rng.Next(0, 512); $y = $rng.Next(0, 512)
    $g.DrawLine($pen, $x, $y, $x + $rng.Next(10, 60), $y + $rng.Next(-12, 12))
}
$pen.Dispose()
$g.Dispose()
Save-Texture $bmp "floor_grime.png"

# ---------------------------------------------------------------------------
# wall_corrugated (512): vertical metal ridges and rivets.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 126 133 140))
for ($x = 0; $x -lt 512; $x += 4) {
    $v = [int](126 + 44 * [Math]::Sin(2.0 * [Math]::PI * $x / 32.0))
    $brush = New-Brush 255 $v ($v + 6) ($v + 12)
    $g.FillRectangle($brush, $x, 0, 4, 512)
    $brush.Dispose()
}
$pen = New-Pen 90 54 58 62 2.0
$g.DrawLine($pen, 0, 128, 512, 128)
$g.DrawLine($pen, 0, 384, 512, 384)
$pen.Dispose()
$rivet = New-Brush 160 185 190 196
for ($x = 16; $x -lt 512; $x += 64) {
    foreach ($y in @(64, 192, 320, 448)) {
        $g.FillEllipse($rivet, $x - 3, $y - 3, 6, 6)
    }
}
$rivet.Dispose()
$g.Dispose()
Save-Texture $bmp "wall_corrugated.png"

# ---------------------------------------------------------------------------
# ceiling_panel (512): suspended ceiling tiles with two light strips.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 176 180 184))
$pen = New-Pen 110 118 122 126 3.0
for ($x = 128; $x -lt 512; $x += 128) { $g.DrawLine($pen, $x, 0, $x, 512) }
for ($y = 128; $y -lt 512; $y += 128) { $g.DrawLine($pen, 0, $y, 512, $y) }
$pen.Dispose()
$light = New-Brush 255 245 244 226
$g.FillRectangle($light, 64, 72, 56, 368)
$g.FillRectangle($light, 392, 72, 56, 368)
$light.Dispose()
$core = New-Brush 255 255 255 246
$g.FillRectangle($core, 76, 84, 32, 344)
$g.FillRectangle($core, 404, 84, 32, 344)
$core.Dispose()
$glow = New-Brush 40 255 246 190
$g.FillRectangle($glow, 48, 64, 88, 384)
$g.FillRectangle($glow, 376, 64, 88, 384)
$glow.Dispose()
$screw = New-Brush 150 94 98 102
foreach ($x in @(32, 224, 288, 480)) {
    foreach ($y in @(32, 224, 288, 480)) {
        $g.FillEllipse($screw, $x - 2, $y - 2, 4, 4)
    }
}
$screw.Dispose()
$g.Dispose()
Save-Texture $bmp "ceiling_panel.png"

# ---------------------------------------------------------------------------
# rack_steel (512): blue steel rack section with orange beams.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 46 75 100))
$orange = New-Brush 255 196 103 34
$g.FillRectangle($orange, 32, 0, 64, 512)
$g.FillRectangle($orange, 416, 0, 64, 512)
$g.FillRectangle($orange, 0, 32, 512, 64)
$g.FillRectangle($orange, 0, 416, 512, 64)
$orange.Dispose()
$dark = New-Pen 110 62 32 12 4.0
$g.DrawLine($dark, 32, 0, 32, 512)
$g.DrawLine($dark, 96, 0, 96, 512)
$g.DrawLine($dark, 416, 0, 416, 512)
$g.DrawLine($dark, 480, 0, 480, 512)
$g.DrawLine($dark, 0, 32, 512, 32)
$g.DrawLine($dark, 0, 96, 512, 96)
$g.DrawLine($dark, 0, 416, 512, 416)
$g.DrawLine($dark, 0, 480, 512, 480)
$dark.Dispose()
$highlight = New-Brush 70 255 210 140
$g.FillRectangle($highlight, 44, 0, 8, 512)
$g.FillRectangle($highlight, 428, 0, 8, 512)
$highlight.Dispose()
$bolt = New-Brush 190 34 40 46
foreach ($x in @(64, 448)) {
    foreach ($y in @(16, 144, 272, 400)) {
        $g.FillEllipse($bolt, $x - 4, $y - 4, 8, 8)
    }
}
$bolt.Dispose()
$g.Dispose()
Save-Texture $bmp "rack_steel.png"

# ---------------------------------------------------------------------------
# Cardboard boxes A/B/C (512): brown board, tape, labels and barcodes.
# ---------------------------------------------------------------------------
function New-Cardboard([string]$variant, [int]$r, [int]$g0, [int]$b, [string]$label) {
    $bmp = [System.Drawing.Bitmap]::new(512, 512)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear((New-Color 255 $r $g0 $b))
    $rng = [System.Random]::new($r * 7 + $g0)
    for ($i = 0; $i -lt 1200; $i++) {
        $x = $rng.Next(0, 512); $y = $rng.Next(0, 512)
        $s = $rng.Next(1, 3); $a = $rng.Next(10, 32)
        $brush = New-Brush $a ($r - 20) ($g0 - 18) ($b - 12)
        $g.FillEllipse($brush, $x, $y, $s, $s)
        $brush.Dispose()
    }
    $tape = New-Brush 210 218 196 156
    $g.FillRectangle($tape, 232, 0, 48, 512)
    $tape.Dispose()
    $tapeEdge = New-Pen 70 150 130 92 2.0
    $g.DrawLine($tapeEdge, 232, 0, 232, 512)
    $g.DrawLine($tapeEdge, 280, 0, 280, 512)
    $tapeEdge.Dispose()
    $labelBg = New-Brush 245 245 241 226
    $g.FillRectangle($labelBg, 96, 128, 320, 200)
    $labelBg.Dispose()
    $labelBorder = New-Pen 180 90 88 80 3.0
    $g.DrawRectangle($labelBorder, 96, 128, 320, 200)
    $labelBorder.Dispose()
    $font = [System.Drawing.Font]::new("Arial", 26, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
    $small = [System.Drawing.Font]::new("Arial", 16, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
    $sf = [System.Drawing.StringFormat]::new()
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
    $ink = New-Brush 255 34 34 34
    $g.DrawString("FRAGILE", $font, $ink, [System.Drawing.RectangleF]::new(96, 138, 320, 54), $sf)
    $g.DrawString($label, $font, $ink, [System.Drawing.RectangleF]::new(96, 190, 320, 54), $sf)
    $g.DrawString("THIS SIDE UP", $small, $ink, [System.Drawing.RectangleF]::new(96, 248, 320, 42), $sf)
    for ($x = 112; $x -lt 400; $x += 12) {
        $w = $rng.Next(2, 8)
        $g.FillRectangle($ink, $x, 286, $w, 28)
    }
    $ink.Dispose()
    $sf.Dispose()
    $font.Dispose()
    $small.Dispose()
    $edge = New-Pen 70 96 68 38 3.0
    $g.DrawLine($edge, 0, 2, 512, 2)
    $g.DrawLine($edge, 0, 510, 512, 510)
    $g.DrawLine($edge, 2, 0, 2, 512)
    $g.DrawLine($edge, 510, 0, 510, 512)
    $edge.Dispose()
    $g.Dispose()
    Save-Texture $bmp "box_cardboard_$variant.png"
}

New-Cardboard "a" 185 138 85 "LOT A-17"
New-Cardboard "b" 196 154 99 "LOT B-04"
New-Cardboard "c" 169 123 76 "LOT C-29"

# ---------------------------------------------------------------------------
# box_priority (512): VIP / Prime 1-Hour Rush - Gold & Royal Purple
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((New-Color 255 45 20 60))
$goldBrush = New-Brush 255 240 190 40
$goldPen = New-Pen 255 240 190 40 6.0
$g.DrawRectangle($goldPen, 8, 8, 496, 496)
$g.FillRectangle($goldBrush, 0, 0, 512, 32)
$g.FillRectangle($goldBrush, 0, 480, 512, 32)
$badge = New-Brush 255 25 10 35
$g.FillRectangle($badge, 48, 80, 416, 350)
$g.DrawRectangle($goldPen, 48, 80, 416, 350)
$fontTitle = [System.Drawing.Font]::new('Arial', 32, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
$fontSub = [System.Drawing.Font]::new('Arial', 20, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
$fontSmall = [System.Drawing.Font]::new('Arial', 14, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
$sf = [System.Drawing.StringFormat]::new()
$sf.Alignment = [System.Drawing.StringAlignment]::Center
$sf.LineAlignment = [System.Drawing.StringAlignment]::Center
$purpleText = New-Brush 255 35 15 45
$g.DrawString('PRIORITY VIP', $fontSub, $purpleText, [System.Drawing.RectangleF]::new(0, 0, 512, 32), $sf)
$g.DrawString('EXPRESS SLA', $fontSub, $purpleText, [System.Drawing.RectangleF]::new(0, 480, 512, 32), $sf)
$g.DrawString('PRIME 1-HR', $fontTitle, $goldBrush, [System.Drawing.RectangleF]::new(48, 100, 416, 60), $sf)
$cyanBrush = New-Brush 255 0 240 255
$g.DrawString('RUSH EXPEDITED', $fontSub, $cyanBrush, [System.Drawing.RectangleF]::new(48, 160, 416, 40), $sf)
$whiteBrush = New-Brush 255 255 255 255
$g.DrawString('PRIORITY DISPATCH GUARANTEED', $fontSmall, $whiteBrush, [System.Drawing.RectangleF]::new(48, 205, 416, 30), $sf)
for ($x = 80; $x -lt 430; $x += 10) {
    $w = [System.Random]::new($x).Next(2, 6)
    $g.FillRectangle($goldBrush, $x, 260, $w, 50)
}
$redLaser = New-Pen 220 255 50 50 3.0
$g.DrawLine($redLaser, 60, 285, 450, 285)
$g.DrawString('*RUSH-TRACK-9942*', $fontSmall, $cyanBrush, [System.Drawing.RectangleF]::new(48, 325, 416, 30), $sf)
$g.Dispose()
Save-Texture $bmp "box_priority.png"

# ---------------------------------------------------------------------------
# box_electronics (512): High-Tech Electronics & Microchips - Cyan/Blue
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((New-Color 255 12 28 52))
$cyanPen = New-Pen 255 0 210 255 2.0
for ($i = 0; $i -lt 16; $i++) {
    $y = 32 * $i + 16
    $g.DrawLine($cyanPen, 0, $y, 100, $y)
    $g.DrawLine($cyanPen, 100, $y, 140, $y + 20)
    $g.DrawLine($cyanPen, 412, $y, 512, $y)
    $g.DrawLine($cyanPen, 372, $y + 20, 412, $y)
}
$chipBrush = New-Brush 255 20 40 70
$g.FillRectangle($chipBrush, 120, 100, 272, 312)
$chipBorder = New-Pen 255 0 240 255 4.0
$g.DrawRectangle($chipBorder, 120, 100, 272, 312)
$g.DrawString('ELECTRONICS', $fontTitle, $cyanBrush, [System.Drawing.RectangleF]::new(120, 120, 272, 50), $sf)
$g.DrawString('FRAGILE / HIGH-TECH', $fontSub, $whiteBrush, [System.Drawing.RectangleF]::new(120, 180, 272, 40), $sf)
$amberBrush = New-Brush 255 255 180 30
$g.DrawString('STATIC SENSITIVE DEVICE', $fontSmall, $amberBrush, [System.Drawing.RectangleF]::new(120, 230, 272, 30), $sf)
for ($x = 150; $x -lt 360; $x += 8) {
    $w = [System.Random]::new($x + 40).Next(2, 5)
    $g.FillRectangle($cyanBrush, $x, 280, $w, 40)
}
$g.DrawString('SKU: EL-9021-X', $fontSmall, $whiteBrush, [System.Drawing.RectangleF]::new(120, 340, 272, 30), $sf)
$g.Dispose()
Save-Texture $bmp "box_electronics.png"

# ---------------------------------------------------------------------------
# box_restock (512): Inbound Restock / Put-Away Crate - Emerald / Forest Green
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((New-Color 255 18 56 36))
$limeBrush = New-Brush 255 60 220 110
$limePen = New-Pen 255 60 220 110 5.0
$g.DrawRectangle($limePen, 10, 10, 492, 492)
$g.FillRectangle($limeBrush, 0, 0, 512, 36)
$g.FillRectangle($limeBrush, 0, 476, 512, 36)
$darkGreenText = New-Brush 255 10 35 20
$g.DrawString('>>> INBOUND FREIGHT >>>', $fontSub, $darkGreenText, [System.Drawing.RectangleF]::new(0, 0, 512, 36), $sf)
$g.DrawString('>>> RACK PUT-AWAY >>>', $fontSub, $darkGreenText, [System.Drawing.RectangleF]::new(0, 476, 512, 36), $sf)
$cratePlate = New-Brush 255 12 40 25
$g.FillRectangle($cratePlate, 60, 90, 392, 330)
$g.DrawRectangle($limePen, 60, 90, 392, 330)
$g.DrawString('RESTOCK', $fontTitle, $limeBrush, [System.Drawing.RectangleF]::new(60, 110, 392, 55), $sf)
$g.DrawString('INVENTORY PUT-AWAY', $fontSub, $whiteBrush, [System.Drawing.RectangleF]::new(60, 175, 392, 40), $sf)
$g.DrawString('BAY-TO-RACK REPLENISHMENT', $fontSmall, $limeBrush, [System.Drawing.RectangleF]::new(60, 230, 392, 30), $sf)
for ($x = 90; $x -lt 420; $x += 9) {
    $w = [System.Random]::new($x + 80).Next(2, 6)
    $g.FillRectangle($limeBrush, $x, 280, $w, 45)
}
$g.DrawString('PALLET MANIFEST: INB-5520', $fontSmall, $whiteBrush, [System.Drawing.RectangleF]::new(60, 345, 392, 30), $sf)
$g.Dispose()
Save-Texture $bmp "box_restock.png"

# ---------------------------------------------------------------------------
# box_biohazard (512): Cryo-Medical / Biohazard - Clean White & Hazard Red
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear((New-Color 255 240 242 245))
$redBrush = New-Brush 255 210 30 30
$redPen = New-Pen 255 210 30 30 6.0
$g.DrawRectangle($redPen, 8, 8, 496, 496)
$g.FillRectangle($redBrush, 0, 0, 512, 36)
$g.FillRectangle($redBrush, 0, 476, 512, 36)
$g.DrawString('CRYO-CONTAINMENT', $fontSub, $whiteBrush, [System.Drawing.RectangleF]::new(0, 0, 512, 36), $sf)
$g.DrawString('TEMPERATURE CONTROLLED', $fontSub, $whiteBrush, [System.Drawing.RectangleF]::new(0, 476, 512, 36), $sf)
$g.FillRectangle($redBrush, 236, 90, 40, 110)
$g.FillRectangle($redBrush, 201, 125, 110, 40)
$blackBrush = New-Brush 255 20 20 20
$g.DrawString('PHARMA / BIO', $fontTitle, $redBrush, [System.Drawing.RectangleF]::new(40, 215, 432, 50), $sf)
$g.DrawString('BIOHAZARD LEVEL 2', $fontSub, $blackBrush, [System.Drawing.RectangleF]::new(40, 270, 432, 35), $sf)
for ($x = 80; $x -lt 430; $x += 9) {
    $w = [System.Random]::new($x + 120).Next(2, 6)
    $g.FillRectangle($blackBrush, $x, 320, $w, 40)
}
$g.DrawString('LOT: CRYO-MED-440', $fontSmall, $redBrush, [System.Drawing.RectangleF]::new(40, 380, 432, 30), $sf)
$g.Dispose()
Save-Texture $bmp "box_biohazard.png"

# ---------------------------------------------------------------------------
# pallet_wood (512): rough planks with grain and nails.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 148 111 66))
$rng = [System.Random]::new(5150)
for ($i = 0; $i -lt 5; $i++) {
    $y = $i * 102
    $shade = 132 + $rng.Next(-12, 16)
    $brush = New-Brush 255 $shade ($shade - 34) ($shade - 70)
    $g.FillRectangle($brush, 0, $y, 512, 100)
    $brush.Dispose()
    $grain = New-Pen 55 ($shade - 40) ($shade - 62) ($shade - 86) 2.0
    for ($j = 0; $j -lt 7; $j++) {
        $yy = $y + $rng.Next(8, 92)
        $g.DrawLine($grain, 0, $yy, 512, $yy + $rng.Next(-5, 6))
    }
    $grain.Dispose()
    $gap = New-Pen 150 70 46 26 3.0
    $g.DrawLine($gap, 0, $y + 101, 512, $y + 101)
    $gap.Dispose()
}
$knot = New-Brush 120 88 58 32
$g.FillEllipse($knot, 84, 142, 18, 12)
$g.FillEllipse($knot, 372, 348, 14, 10)
$knot.Dispose()
$nail = New-Brush 210 58 56 54
foreach ($x in @(30, 482)) {
    foreach ($y in @(50, 152, 254, 356, 458)) {
        $g.FillEllipse($nail, $x - 3, $y - 3, 6, 6)
    }
}
$nail.Dispose()
$g.Dispose()
Save-Texture $bmp "pallet_wood.png"

# ---------------------------------------------------------------------------
# robot_body (512): blue-grey painted metal with warning stripe and vents.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 55 98 126))
$panel = New-Pen 130 24 48 64 4.0
$g.DrawLine($panel, 0, 96, 512, 96)
$g.DrawLine($panel, 0, 416, 512, 416)
$g.DrawLine($panel, 96, 96, 96, 416)
$g.DrawLine($panel, 416, 96, 416, 416)
$panel.Dispose()
$vent = New-Pen 120 22 42 56 4.0
for ($y = 140; $y -lt 220; $y += 16) { $g.DrawLine($vent, 128, $y, 384, $y) }
$vent.Dispose()
$hazard = New-Brush 255 228 180 28
$g.FillRectangle($hazard, 0, 430, 512, 52)
$hazard.Dispose()
$stripe = New-Brush 255 32 32 30
for ($x = -512; $x -lt 1024; $x += 64) {
    $points = [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new($x, 430),
        [System.Drawing.Point]::new($x + 24, 430),
        [System.Drawing.Point]::new($x + 24 + 52, 482),
        [System.Drawing.Point]::new($x + 52, 482)
    )
    $g.FillPolygon($stripe, $points)
}
$stripe.Dispose()
$font = [System.Drawing.Font]::new("Arial", 34, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
$sf = [System.Drawing.StringFormat]::new()
$sf.Alignment = [System.Drawing.StringAlignment]::Center
$sf.LineAlignment = [System.Drawing.StringAlignment]::Center
$ink = New-Brush 230 235 240 244
$g.DrawString("W-07", $font, $ink, [System.Drawing.RectangleF]::new(96, 240, 320, 60), $sf)
$ink.Dispose()
$sf.Dispose()
$font.Dispose()
$screw = New-Brush 180 20 36 48
foreach ($x in @(32, 480)) {
    foreach ($y in @(32, 480)) {
        $g.FillEllipse($screw, $x - 4, $y - 4, 8, 8)
    }
}
$screw.Dispose()
$g.Dispose()
Save-Texture $bmp "robot_body.png"

# ---------------------------------------------------------------------------
# robot_tire (256): dark rubber tread blocks.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(256, 256)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 22 22 24))
for ($x = 0; $x -lt 256; $x += 32) {
    $block = New-Brush 255 44 44 48
    $g.FillRectangle($block, $x + 2, 0, 16, 256)
    $block.Dispose()
}
for ($y = 0; $y -lt 256; $y += 64) {
    $groove = New-Brush 255 12 12 14
    $g.FillRectangle($groove, 0, $y, 256, 10)
    $groove.Dispose()
}
$highlight = New-Brush 45 120 120 128
$g.FillRectangle($highlight, 0, 24, 256, 4)
$g.FillRectangle($highlight, 0, 152, 256, 4)
$highlight.Dispose()
$g.Dispose()
Save-Texture $bmp "robot_tire.png"

# ---------------------------------------------------------------------------
# robot_warning (256): transparent alpha decal with a yellow warning triangle.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(256, 256)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear([System.Drawing.Color]::Transparent)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$yellow = New-Brush 255 242 196 36
$black = New-Pen 255 24 24 24 9.0
$points = [System.Drawing.Point[]]@(
    [System.Drawing.Point]::new(128, 18),
    [System.Drawing.Point]::new(238, 220),
    [System.Drawing.Point]::new(18, 220)
)
$g.FillPolygon($yellow, $points)
$g.DrawPolygon($black, $points)
$yellow.Dispose()
$black.Dispose()
$mark = New-Brush 255 24 24 24
$g.FillRectangle($mark, 119, 78, 18, 88)
$g.FillEllipse($mark, 119, 184, 18, 18)
$mark.Dispose()
$g.Dispose()
Save-Texture $bmp "robot_warning.png"

# ---------------------------------------------------------------------------
# conveyor_belt (512): ribbed black belt with metal side rails.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear((New-Color 255 34 35 37))
for ($y = 0; $y -lt 512; $y += 32) {
    $rib = New-Brush 255 55 56 60
    $g.FillRectangle($rib, 0, $y, 512, 12)
    $rib.Dispose()
    $groove = New-Brush 255 18 18 20
    $g.FillRectangle($groove, 0, $y + 18, 512, 8)
    $groove.Dispose()
}
$rail = New-Brush 255 118 123 128
$g.FillRectangle($rail, 0, 0, 512, 16)
$g.FillRectangle($rail, 0, 496, 512, 16)
$rail.Dispose()
$bolt = New-Brush 200 54 58 62
for ($x = 16; $x -lt 512; $x += 64) {
    $g.FillEllipse($bolt, $x - 3, 5, 6, 6)
    $g.FillEllipse($bolt, $x - 3, 501, 6, 6)
}
$bolt.Dispose()
$g.Dispose()
Save-Texture $bmp "conveyor_belt.png"

# ---------------------------------------------------------------------------
# glow_soft (128): transparent radial light blob.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(128, 128)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear([System.Drawing.Color]::Transparent)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
for ($r = 64; $r -ge 0; $r--) {
    $t = 1.0 - ($r / 64.0)
    $a = [int](255.0 * [Math]::Pow($t, 1.35))
    $brush = New-Brush $a 255 235 170
    $g.FillEllipse($brush, 64 - $r, 64 - $r, 2 * $r, 2 * $r)
    $brush.Dispose()
}
$core = New-Brush 255 255 255 236
$g.FillEllipse($core, 56, 56, 16, 16)
$core.Dispose()
$g.Dispose()
Save-Texture $bmp "glow_soft.png"

# ---------------------------------------------------------------------------
# hud_font (512): transparent 8x8 glyph atlas placeholder.
# ---------------------------------------------------------------------------
$bmp = [System.Drawing.Bitmap]::new(512, 512)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.Clear([System.Drawing.Color]::Transparent)
$g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
$font = [System.Drawing.Font]::new("Consolas", 34, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
$sf = [System.Drawing.StringFormat]::new()
$sf.Alignment = [System.Drawing.StringAlignment]::Center
$sf.LineAlignment = [System.Drawing.StringAlignment]::Center
$ink = New-Brush 255 255 255 255
$chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:;!?+-*/()[]<>#%&@`$^_=|~'{"
for ($i = 0; $i -lt 64; $i++) {
    $cx = ($i % 8) * 64
    $cy = [int]([Math]::Floor($i / 8)) * 64
    $cell = [System.Drawing.RectangleF]::new($cx, $cy, 64, 64)
    $ch = $chars.Substring($i, 1)
    $g.DrawString($ch, $font, $ink, $cell, $sf)
}
$ink.Dispose()
$sf.Dispose()
$font.Dispose()
$g.Dispose()
Save-Texture $bmp "hud_font.png"

Write-Host "Done: 17 placeholder textures."
