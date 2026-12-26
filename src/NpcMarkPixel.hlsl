// NpcMarkPixel.hlsl -- (Sanctuary) the PIXEL-ART NPC MARKS: the other looks of NpcMark.hlsl's "!" bubble, picked
// with config QuestMarkerType (0 = the bubble, NpcMark.hlsl): 1 / 2 a golden exclamation mark, 3 / 4 a golden
// crown, 5 / 6 a deep blue star -- the odd ones stand still, the even ones move. Drawn by code here; no art file.
// Same driver (dx_utility.cpp NpcMark_Present), same quad, constants and blending as NpcMark.hlsl -- see there
// and NpcMark.cpp. One mark pixel = one 1x game px, so the marks match the sprites around them at every zoom.
// They stay inside NPC_MARK_LEFT / RIGHT / UP / DOWN (NpcMark.cpp), glow and movement included.
// THE MOVEMENT: the exclamation mark bobs, the crown turns about its axis and bobs a little, the star brightens
// and dims. The bobbing goes in whole window px and carries the mark's pixel grid along, so it is smooth and the
// pixels keep their shape.
// t0 = the position in the mark: 1x game px from its centre (x right, y down)
// s0 = the COVER: 1 where the UI was drawn over the mark
// c0 = x one window px in mark units, y opacity (the palette fade), z 1 = the red screen, w the time in seconds,
//      wrapped at LOOP (dx_utility.cpp NpcMark_Present: a whole number of every period below); < 0 = stands still
// c1 = rgb the colour the red screen gives the bubble; here every colour becomes a shade of it
// c2 = x the shape: 1 exclamation mark, 2 crown, 3 star
// c3 = where this mark's cover cell is: its uv = t0 * c3.xy + c3.zw
sampler2D cover : register(s0);
float4 k : register(c0);
float4 redLens : register(c1);
float4 shape : register(c2);
float4 coverMap : register(c3);

static const float TAU = 6.2831853;
static const float EXCL_SEC = 2.4, EXCL_PX = 2.0;		// the exclamation mark: one bob, how far each way
static const float TURN_SEC = 7.0;						// the crown: one full turn
static const float CROWN_SEC = 2.8, CROWN_PX = 1.25;	// ... one bob, how far each way
static const float STAR_SEC = 2.8;						// the star: one flare-up
static const float AA = 0.3;							// edge softness; small, for hard pixels
static const float3 LENS = float3(0.98, 0.92, 0.62);	// NpcMark.hlsl LENS: what c1 stands for
static const float3 LUM = float3(0.299, 0.587, 0.114);

// a over b, both premultiplied
float4 Over(float4 a, float4 b){ return a + b * (1.0 - a.a); }

// ---- the exclamation mark: a bar that narrows downward and a square dot ----
float RoundBox(float2 p, float2 b, float r)
{
	float2 q = abs(p) - b + r;
	return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float4 Exclamation(float2 p)
{
	float w = lerp(4.1, 2.5, saturate((p.y + 12.0) / 17.0));
	float d = min(RoundBox(p - float2(0.0, -3.5), float2(w, 8.5), 1.6), RoundBox(p - float2(0.0, 9.3), float2(2.7, 2.6), 1.2));
	bool dot_ = p.y > 6.0;
	float u = p.x / (dot_ ? 2.7 : w), v = dot_ ? (p.y - 9.3) / 2.6 : (p.y + 3.5) / 8.5;
	float3 c = lerp(float3(1.0, 0.93, 0.13), float3(0.93, 0.74, 0.10), smoothstep(-0.5, 0.9, v + 0.35 * u));
	c = lerp(c, float3(0.66, 0.55, 0.02), smoothstep(0.25, 0.75, u + 0.18 * v));								// the shaded right side
	c = lerp(c, float3(1.0, 1.0, 0.66), (1.0 - smoothstep(0.15, 0.75, length(float2(u + 0.35, (v + 0.62) * 1.3)))) * 0.9);	// the glint
	c = lerp(c, float3(0.17, 0.12, 0.06), smoothstep(-1.15 - AA * 0.5, -1.15 + AA * 0.5, d));					// the outline
	float a = saturate(0.5 - d / AA), g = 0.22 * exp(-max(d, 0.0) / 2.2);
	return Over(float4(c * a, a), float4(float3(1.0, 0.85, 0.25) * g, g));
}

// ---- the crown: the wall of a cup that widens upward, 5 points, seen slightly from above. Each pixel meets the
// wall twice: in front and, through the gaps between the points, at the back (seen from inside) ----
static const float SIN_T = 0.17, COS_T = 0.985;		// how far from above
static const float SIZE = 0.85;						// the numbers below are for 1.0
static const float R0 = 10.4, FLARE = 0.22;			// the radius at the bottom, its growth per px of height

float4 CrownSide(float2 p, float side, float turn)
{
	// where the pixel meets the wall: h the height on it, r the radius there, c the cosine of the angle round it
	float h = 6.0, r = R0, c = 0.0;
	[unroll] for (int i = 0; i < 3; ++i)
	{
		r = R0 + FLARE * h;
		c = side * sqrt(max(1.0 - p.x * p.x / (r * r), 0.0));
		h = clamp((r * c * SIN_T - p.y) / COS_T, -3.0, 22.0);
	}
	c = side * max(abs(c), 0.02);
	float th = atan2(p.x / r, c);										// 0 = facing us
	float w = frac((th + turn) * (5.0 / TAU) + 0.5) - 0.5;				// -0.5 .. 0.5 across one point, 0 at its tip
	float n = max(1.0 - 2.0 * abs(w), 1e-3), n6 = pow(n, 0.6);
	// how far below the top edge (5.6 + 11.4 * n ^ 1.6), and that edge's slope: px from it, not just px under it
	float below = 5.6 + 11.4 * n * n6 - h;
	float gx = (SIN_T / COS_T * p.x - sign(w) * (11.4 * 1.6 * 10.0 / TAU) * n6) / (r * c);
	float d = min(min(below / length(float2(gx, 1.0 / COS_T)), h), R0 + FLARE * h - abs(p.x)) * SIZE;	// px inside the edge
	float l = saturate(0.72 * abs(c) - 0.55 * p.x / r * side);					// lit from the upper left
	// v = how bright, 0..1
	float v = 0.22 + 0.31 * smoothstep(0.05, 0.6, l) + 0.12 * smoothstep(0.55, 0.85, l) + 0.09 * smoothstep(0.86, 0.915, l);
	v *= 1.0 - 0.35 * (1.0 - smoothstep(0.0, 0.5, abs(h - 3.1))) - 0.30 * (1.0 - smoothstep(1.2, 1.9, h));	// the band
	if (side < 0.0) v *= 0.62;																// the inside is darker
	v *= lerp(0.58, 1.0, smoothstep(0.75 - AA * 0.5, 0.75 + AA * 0.5, d));				// the outline: the same gold, darker
	// the game's own gold: the yellow ramp of its palette (192 ... 207), dark to light
	float3 w4 = saturate(v * 4.0 - float3(0.0, 1.0, 2.0));
	float3 col = lerp(float3(0.102, 0.078, 0.031), float3(0.357, 0.318, 0.204), w4.x);
	col = lerp(col, float3(0.596, 0.545, 0.365), w4.y);
	col = lerp(col, float3(0.800, 0.718, 0.459), w4.z);
	float a = saturate(0.5 + d / AA);
	return float4(col * a, a);
}

float4 Crown(float2 p, float turn)
{
	p /= SIZE;
	p.y -= 7.0;
	float4 f = Over(CrownSide(p, 1.0, turn), CrownSide(p, -1.0, turn));
	float g = 0.05 * exp(-max(length(p / float2(1.25, 1.0) + float2(0.0, 6.0)) - 8.5, 0.0) / 2.4);
	return Over(f, float4(float3(0.80, 0.72, 0.46) * g, g));
}

// ---- the star: four long rays, four short ones between them, a bright core; g = how far it flares up, 0..1 ----
float4 Star(float2 p, float g)
{
	float2 a = abs(p) / (13.5 + 2.5 * g), b = abs(float2(p.x + p.y, p.x - p.y)) * 0.7071 / (8.5 + 1.5 * g);
	a = pow(max(a, 1e-4), 0.56); b = pow(max(b, 1e-4), 0.6);
	float r = length(p);
	float v = max(max(1.0 - a.x - a.y, 0.85 * (1.0 - b.x - b.y)), 0.0) * (0.95 + 0.30 * g) + 0.42 * exp(-r * r / (5.0 + 5.0 * g));
	float4 w = saturate(v * 4.08 - float4(0.0, 1.0, 2.0, 3.0));		// dark blue to nearly white
	float3 c = lerp(float3(0.063, 0.094, 0.227), float3(0.133, 0.227, 0.486), w.x);
	c = lerp(c, float3(0.243, 0.392, 0.722), w.y);
	c = lerp(c, float3(0.471, 0.627, 0.886), w.z);
	c = lerp(c, float3(0.808, 0.878, 0.980), w.w);
	float al = smoothstep(0.0, 0.16, v), h = (0.18 + 0.30 * g) * exp(-r / (4.0 + 2.0 * g)) * (1.0 - smoothstep(12.0, 18.0, r));
	return Over(float4(c * al, al), float4(float3(0.22, 0.40, 0.85) * h, h));
}

float4 main_npcmarkpixel(float2 t0 : TEXCOORD0) : COLOR
{
	float t = max(k.w, 0.0), moves = k.w < 0.0 ? 0.0 : 1.0;
	float bob = shape.x < 1.5 ? EXCL_PX * sin(TAU * t / EXCL_SEC) : shape.x < 2.5 ? CROWN_PX * sin(TAU * t / CROWN_SEC) : 0.0;
	float2 p = t0;
	p.y -= floor(bob / k.x + 0.5) * k.x;		// whole window px
	p = floor(p) + 0.5;							// the mark's own pixels
	float4 o;
	[branch] if (shape.x < 1.5) o = Exclamation(p);
	else [branch] if (shape.x < 2.5) o = Crown(p, t * TAU / TURN_SEC);
	else o = Star(p, moves > 0.5 ? 0.5 - 0.5 * cos(TAU * t / STAR_SEC) : 0.35);
	// the red screen: shades of the red the 8-bit XLAT gives (o is premultiplied, so its opacity stays in)
	if (k.z > 0.5) o.rgb = redLens.rgb * (dot(o.rgb, LUM) / dot(LENS, LUM));
	return o * (k.y * (1.0 - tex2D(cover, t0 * coverMap.xy + coverMap.zw).r));
}
