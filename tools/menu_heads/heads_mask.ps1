# Draws each header's text, white on black, in Square 721 Bold, into a 460 x 80 raw grey file: the left at 12, the baseline at 58,
# the size made smaller when the text would pass x 448.
param([string]$Font, [string]$Out)
Add-Type -AssemblyName System.Drawing
$texts = [ordered]@{
  advanced='Advanced controls'; advoptions='Advanced options'; audio='Audio'; browse='Browse Content'; config='Configuration'; controls='Controls';
  creategame='Create game'; custom='Custom game'; customize='Customize'; gameopts='Game options'; gamepad='Gamepad';
  gyro='Gyroscope'; inetgames='Internet games'; lan='LAN game'; load='Load game'; multi='Multiplayer'; newgame='New game';
  save='Save game'; saveload='Save/load game'; touch='Touch'; touch_buttons='Touch buttons'; touch_options='Touch options';
  video='Video'; vidmodes='Video modes'; vidoptions='Video options'
}
$pfc = New-Object System.Drawing.Text.PrivateFontCollection
$pfc.AddFontFile($Font)
$family = $pfc.Families[0]
$fmt = [System.Drawing.StringFormat]::GenericTypographic
foreach ($k in $texts.Keys) {
  $text = $texts[$k]
  $em = 42.0
  while ($true) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $asc = $em * $family.GetCellAscent([System.Drawing.FontStyle]::Regular) / $family.GetEmHeight([System.Drawing.FontStyle]::Regular)
    $path.AddString($text, $family, [int][System.Drawing.FontStyle]::Regular, $em, (New-Object System.Drawing.PointF(12, (58 - $asc))), $fmt)
    $b = $path.GetBounds()
    if ($b.Right -le 448 -or $em -le 20) { break }
    $path.Dispose(); $em -= 1
  }
  $bmp = New-Object System.Drawing.Bitmap(460, 80, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.Clear([System.Drawing.Color]::Black)
  $g.FillPath([System.Drawing.Brushes]::White, $path)
  $g.Dispose()
  $raw = New-Object byte[] (460 * 80)
  for ($y = 0; $y -lt 80; $y++) { for ($x = 0; $x -lt 460; $x++) { $raw[$y * 460 + $x] = $bmp.GetPixel($x, $y).R } }
  [IO.File]::WriteAllBytes((Join-Path $Out "mask_$k.raw"), $raw)
  "{0,-14} {1,5:N1}px  right {2:N0}" -f $k, $em, $b.Right
  $bmp.Dispose(); $path.Dispose()
}
