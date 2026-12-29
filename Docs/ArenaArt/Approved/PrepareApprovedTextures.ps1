$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$src=Join-Path (Get-Location) 'Saved\ApprovedArenaAssets'
$out=Join-Path (Get-Location) 'Docs\ArenaArt\Approved'
New-Item -ItemType Directory -Path $out -Force|Out-Null
function Crop-Sprite($file,$x,$y,$w,$h,$name) {
 $original=[System.Drawing.Bitmap]::new((Join-Path $src $file))
 $b=[System.Drawing.Bitmap]::new(256,256,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
 $g=[System.Drawing.Graphics]::FromImage($b);$g.Clear([System.Drawing.Color]::Transparent)
 $g.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
 $g.PixelOffsetMode=[System.Drawing.Drawing2D.PixelOffsetMode]::Half
 $factor=220.0/[Math]::Max($w,$h);$dw=[int]($w*$factor);$dh=[int]($h*$factor)
 $dst=[System.Drawing.Rectangle]::new([int]((256-$dw)/2),[int]((256-$dh)/2),$dw,$dh)
 $r=[System.Drawing.Rectangle]::new($x,$y,$w,$h)
 $g.DrawImage($original,$dst,$r,[System.Drawing.GraphicsUnit]::Pixel)
 $b.Save((Join-Path $out ($name+'.png')),[System.Drawing.Imaging.ImageFormat]::Png)
 $g.Dispose();$b.Dispose();$original.Dispose()
}
Crop-Sprite 'factory-interior-props.png' 2 3 124 62 'T_Industrial_Workbench'
Crop-Sprite 'factory-interior-props.png' 449 0 129 129 'T_Industrial_Shelf'
Crop-Sprite 'factory-interior-props.png' 270 203 36 54 'T_Industrial_Forklift'
Crop-Sprite 'factory-interior-props.png' 319 130 65 63 'T_Industrial_Console'
Crop-Sprite 'arcade_upright_neon_blue.png' 288 0 96 96 'T_Arcade_BlueCabinet'
Crop-Sprite 'arcade_upright_neon_red.png' 384 0 96 96 'T_Arcade_RedCabinet'
Crop-Sprite 'pinball_widebody_teal.png' 288 0 96 96 'T_Arcade_Pinball'
Crop-Sprite 'arcade_racing_sitdown_yellow.png' 288 0 96 96 'T_Arcade_Racer'
Crop-Sprite 'arcade_bartop_mini.png' 288 0 96 96 'T_Arcade_Mini'
$original=[System.Drawing.Image]::FromFile((Join-Path $src 'concrete.jpg'))
foreach($t in @(@('Industrial',0.75,0.76,0.78),@('Holographic',0.48,0.60,0.70),@('Arcade',0.58,0.53,0.73))){
 $b=[System.Drawing.Bitmap]::new(1024,1024,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
 $g=[System.Drawing.Graphics]::FromImage($b)
 $m=[System.Drawing.Imaging.ColorMatrix]::new();$m.Matrix00=[single]$t[1];$m.Matrix11=[single]$t[2];$m.Matrix22=[single]$t[3]
 $attrs=[System.Drawing.Imaging.ImageAttributes]::new();$attrs.SetColorMatrix($m)
 $g.DrawImage($original,[System.Drawing.Rectangle]::new(0,0,1024,1024),0,0,$original.Width,$original.Height,[System.Drawing.GraphicsUnit]::Pixel,$attrs)
 $b.Save((Join-Path $out ("T_Quiet_"+$t[0]+".png")),[System.Drawing.Imaging.ImageFormat]::Png)
 $attrs.Dispose();$g.Dispose();$b.Dispose()
}
$original.Dispose()

