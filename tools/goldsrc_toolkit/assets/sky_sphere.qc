/*
  sky_sphere.mdl  -  procedural cloud sphere for GoldSrc / Half-Life
  Spherified cube, radius 2027.52 (4055-unit dia = 99% of the 4096 sphere), z-up.
  1734 verts / 3072 tris, 6 meshes (one per face), 6 procedurally generated textures.
  The clouds come from a 3D noise field (domain-warped fBm) sampled at each texel's
  position on the sphere, so the texture is continuous across ALL 6 face edges and
  corners - no seams anywhere. Faces point OUTWARD. Idle = slow rotation about a
  fixed random axis, 120 frames @ 4 fps, looped.
*/
$modelname "sky_sphere.mdl"
$cd "."
$cdtexture "."
$scale 1.0
$cliptotextures
$texrendermode "cloud0.bmp" flatshade
$texrendermode "cloud1.bmp" flatshade
$texrendermode "cloud2.bmp" flatshade
$texrendermode "cloud3.bmp" flatshade
$texrendermode "cloud4.bmp" flatshade
$texrendermode "cloud5.bmp" flatshade
$body body "sky_sphere_ref"
$sequence idle "sky_sphere_idle" fps 4 loop
