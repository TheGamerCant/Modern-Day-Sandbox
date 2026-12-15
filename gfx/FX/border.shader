Includes = {
	"constants.fxh"
	"standardfuncsgfx.fxh"
	"pdxmap.fxh"
	"shadow.fxh"
	"fow.fxh"
}

PixelShader =
{
	Samplers =
	{
		BorderDiffuse =
		{
			Index = 0
			MipMapLodBias = 0.0		// vanilla -0.5; a negative bias sharpens but makes thin borders shimmer when zoomed out
			MipMapMaxLod = 4
			MipMapMinLod = 0
			MagFilter = "Linear"
			MinFilter = "Linear"
			MipFilter = "Linear"
			AddressU = "Wrap"
			AddressV = "Clamp"
		}
		SnowMudData =
		{
			Index = 1
			MagFilter = "Linear"
			MinFilter = "Linear"
			MipFilter = "Linear"
			AddressU = "Wrap"
			AddressV = "Wrap"
		}
		IntelMap =
		{
			Index = 2
			MagFilter = "Linear"
			MinFilter = "Linear"
			MipFilter = "Linear"
			AddressU = "Wrap"
			AddressV = "Wrap"
		}
		ShadowMap =
		{
			Index = 3
			MagFilter = "Linear"
			MinFilter = "Linear"
			MipFilter = "Linear"
			AddressU = "Wrap"
			AddressV = "Wrap"
			Type = "Shadow"
		}
	}
}


VertexStruct VS_INPUT_BORDER
{
    float3 position			: POSITION;
	int2 uv					: TEXCOORD0;
};

VertexStruct VS_OUTPUT_BORDER
{
    float4 position			: PDX_POSITION;
	float3 pos				: TEXCOORD0;
	float2 uv				: TEXCOORD1;
	float4 vScreenCoord		: TEXCOORD2;
};


ConstantBuffer( 2, 48 )
{
	float4 vSelectionColor;
	float2 vTime_Transparency;
};



VertexShader =
{
	MainCode VertexShader
	[[
		VS_OUTPUT_BORDER main( const VS_INPUT_BORDER VertexIn )
		{
			VS_OUTPUT_BORDER VertexOut;
		
			float4 pos = float4( VertexIn.position, 1.0f );
		
			float vClampHeight = saturate( ( WATER_HEIGHT - VertexIn.position.y ) * 10000 );
		
			pos.y = vClampHeight * WATER_HEIGHT + ( 1.0f - vClampHeight ) * pos.y;
			VertexOut.pos = pos.xyz;
		
			float4 vDistortedPos = pos - float4( vCamLookAtDir * 0.05f, 0.0f );
			pos = mul( ViewProjectionMatrix, pos );
			
			// move z value slightly closer to camera to avoid intersections with terrain
			float vNewZ = dot( vDistortedPos, float4( GetMatrixData( ViewProjectionMatrix, 2, 0 ), GetMatrixData( ViewProjectionMatrix, 2, 1 ), GetMatrixData( ViewProjectionMatrix, 2, 2 ), GetMatrixData( ViewProjectionMatrix, 2, 3 ) ) );
			VertexOut.position = float4( pos.xy, vNewZ, pos.w );
		
			VertexOut.uv = VertexIn.uv;
			
			// Output the screen-space texture coordinates
			VertexOut.vScreenCoord.x = ( VertexOut.position.x * 0.5 + VertexOut.position.w * 0.5 );
			VertexOut.vScreenCoord.y = ( VertexOut.position.w * 0.5 - VertexOut.position.y * 0.5 );
		#ifdef PDX_OPENGL
			VertexOut.vScreenCoord.y = -VertexOut.vScreenCoord.y;
		#endif		
			VertexOut.vScreenCoord.z = VertexOut.position.w;
			VertexOut.vScreenCoord.w = VertexOut.position.w;	
			
			return VertexOut;
		}
		
		
	]]
}

PixelShader =
{
	MainCode PixelShader
	[[
		// ---------------------------------------------------------------
		// Anti-aliasing settings (Modern-Day-Sandbox)
		// ---------------------------------------------------------------
		// Set any of these to 0.0 to switch that part off.
		static const float BORDER_AA_SUPERSAMPLE	= 1.0f;		// 4-tap rotated-grid supersample of the border texture
		static const float BORDER_AA_EDGE			= 1.0f;		// fade the hard geometric edges of the border strip
		static const float BORDER_AA_SUBPIXEL		= 1.0f;		// fade borders thinner than a pixel instead of letting them flicker
		static const float BORDER_AA_EDGE_PIXELS	= 1.0f;		// width of the edge fade, in screen pixels
		static const float BORDER_AA_MIN_COVERAGE	= 0.35f;	// lowest opacity a sub-pixel border fades to

		float4 SampleBorderAA( float2 vTexCoord )
		{
			float4 vCenter = tex2D( BorderDiffuse, vTexCoord );
			if( BORDER_AA_SUPERSAMPLE <= 0.0f )
				return vCenter;

			// Screen-space footprint of one pixel in texture space
			float2 vDX = ddx( vTexCoord );
			float2 vDY = ddy( vTexCoord );

			// Rotated-grid sample pattern (same as 4x RGSS MSAA)
			float4 vSum = tex2D( BorderDiffuse, vTexCoord + vDX * -0.125f + vDY * -0.375f );
			vSum += tex2D( BorderDiffuse, vTexCoord + vDX *  0.375f + vDY * -0.125f );
			vSum += tex2D( BorderDiffuse, vTexCoord + vDX *  0.125f + vDY *  0.375f );
			vSum += tex2D( BorderDiffuse, vTexCoord + vDX * -0.375f + vDY *  0.125f );

			return lerp( vCenter, vSum * 0.25f, BORDER_AA_SUPERSAMPLE );
		}

		float CalcBorderCoverage( float vAcross )
		{
			// uv.x runs 0 -> 1 across the width of the border strip.
			// fwidth tells us how much of that 0 -> 1 range one screen pixel covers.
			float vPixelSize = max( fwidth( vAcross ), 0.00001f );

			// 1) Edge AA: ramp alpha from 0 at the strip edge to 1 a pixel inside it
			float vEdgeDist = min( vAcross, 1.0f - vAcross );
			float vEdge = saturate( vEdgeDist / ( vPixelSize * BORDER_AA_EDGE_PIXELS ) );
			vEdge = lerp( 1.0f, vEdge, BORDER_AA_EDGE );

			// 2) Sub-pixel AA: strip width in pixels is 1 / vPixelSize. Below one pixel,
			//    scale opacity by the fraction of the pixel actually covered.
			float vSubPixel = max( saturate( 1.0f / vPixelSize ), BORDER_AA_MIN_COVERAGE );
			vSubPixel = lerp( 1.0f, vSubPixel, BORDER_AA_SUBPIXEL );

			return vEdge * vSubPixel;
		}

		float4 main( VS_OUTPUT_BORDER Input ) : PDX_COLOR
		{
			float2 vTexCoord = float2( Input.uv.y * BORDER_TILE, Input.uv.x );
			float4 vColor = SampleBorderAA( vTexCoord );
			float vCoverage = CalcBorderCoverage( Input.uv.x );

			//float4 vMudSnow = GetMudSnowColor( Input.pos, SnowMudData );
			//float vIsSnow = saturate( GetSnow( vMudSnow ) * 5.0 );
			//vColor.rgb = lerp(vColor.rgb, vec3(0.5) - vColor.rgb, (1.0 - vIsSnow));

			float vPulseFactor = saturate( smoothstep( 0.0f, 1.0f, ( 0.8f - abs( Input.uv.x - 0.5f ) ) + sin( vTime_Transparency.x * 2.5f ) * 0.15f ) ) * vSelectionColor.a;
			vColor.rgb = saturate( vColor.rgb + vSelectionColor.rgb * saturate( vPulseFactor - vColor.a * 0.35f ) );

			// Grab the shadow term
			float fShadowTerm = GetShadowScaled( SHADOW_WEIGHT_BORDER, Input.vScreenCoord, ShadowMap );
			vColor.rgb *=  fShadowTerm;

			float3 vFOW = ApplyFOW( vColor.rgb, ShadowMap, Input.vScreenCoord );
			vColor.rgb = lerp( vFOW, vColor.rgb, BORDER_FOW_REMOVAL_FACTOR );

			vColor.rgb = ApplyDistanceFog( vColor.rgb, Input.pos ) * max( 1.0f, vPulseFactor );
			vColor.rgb = DayNightWithBlend( vColor.rgb, CalcGlobeNormal( Input.pos.xz ), 1.0 );

			float vAlpha = max( vColor.a, vPulseFactor - 0.2f ) * vCoverage;
			return float4( vColor.rgb, vAlpha * vTime_Transparency.y );
		}

		/*
		
		Vanilla
		
		float4 main( VS_OUTPUT_BORDER Input ) : PDX_COLOR
		{
			float4 vColor = tex2D( BorderDiffuse, float2( Input.uv.y * BORDER_TILE, Input.uv.x ) );
						
			//float4 vMudSnow = GetMudSnowColor( Input.pos, SnowMudData );	
			//float vIsSnow = saturate( GetSnow( vMudSnow ) * 5.0 );
			//vColor.rgb = lerp(vColor.rgb, vec3(0.5) - vColor.rgb, (1.0 - vIsSnow));
			
			float vPulseFactor = saturate( smoothstep( 0.0f, 1.0f, ( 0.8f - abs( Input.uv.x - 0.5f ) ) + sin( vTime_Transparency.x * 2.5f ) * 0.15f ) ) * vSelectionColor.a; 
			vColor.rgb = saturate( vColor.rgb + vSelectionColor.rgb * saturate( vPulseFactor - vColor.a * 0.35f ) );
			
			// Grab the shadow term
			float fShadowTerm = GetShadowScaled( SHADOW_WEIGHT_BORDER, Input.vScreenCoord, ShadowMap );		
			vColor.rgb *=  fShadowTerm;
			
			float3 vFOW = ApplyFOW( vColor.rgb, ShadowMap, Input.vScreenCoord );
			vColor.rgb = lerp( vFOW, vColor.rgb, BORDER_FOW_REMOVAL_FACTOR );
		
			vColor.rgb = ApplyDistanceFog( vColor.rgb, Input.pos ) * max( 1.0f, vPulseFactor );
			vColor.rgb = DayNightWithBlend( vColor.rgb, CalcGlobeNormal( Input.pos.xz ), 1.0 );
			
			return float4( vColor.rgb, max( vColor.a, vPulseFactor - 0.2f ) * vTime_Transparency.y );
		}
		*/
	]]
}


BlendState BlendState
{
	BlendEnable = yes
	AlphaTest = no
	SourceBlend = "src_alpha"
	DestBlend = "inv_src_alpha"
	WriteMask = "RED|GREEN|BLUE"
}


Effect border
{
	VertexShader = "VertexShader"
	PixelShader = "PixelShader"
}

