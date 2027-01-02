#include "mundo.hlsli"
cbuffer Cosa : register(b4) {
    float4 W0, W1, W2;      // de la figura al mundo
    float4 Tinte;   // color; w: opacidad
    float4 Otro;    // segundo color; w: brillo propio
    float4 Mate;    // metal, rugosidad, cristal, 1 si lleva una foto
    float4 Rep;     // cómo se repite, cuántos, separación, variación
    float4 Vivo;    // giro propio, giro del conjunto, música, 1 si se dibuja el reflejo
    float4 Piel;    // tipo de superficie, tamaño del dibujo, relieve, 1 si es una figura de cuatro dimensiones (w: número de aristas)
};
struct F { float4 pos : SV_Position; float3 p : TEXCOORD0; float3 n : TEXCOORD1; float3 o : TEXCOORD2; float2 uv : TEXCOORD3; float4 c : COLOR0; float2 k : TEXCOORD4; nointerpolation float2 m : TEXCOORD5; };      // p: en el mundo; o: en la propia figura; k: brillo extra y altura sobre el suelo
