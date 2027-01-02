#include "comun.hlsli"
// Capas de los fondos creados por el usuario. El lienzo es siempre de 16:9 y cubre la pantalla entera, sea cual sea su forma.
cbuffer Capa : register(b1) {
    float4 R0;      // centro (xy) y media medida (zw), en píxeles
    float4 R1;      // coseno y seno del giro; z: redondeo de las esquinas en píxeles; w: 0 si la capa solo suma luz
    float4 Tin;     // color y opacidad
    float4 Tin2;    // segundo color; w: cuánto late con la música
    float4 Q;       // estilo, fuerza, velocidad, tamaño
    float4 Cv;      // lienzo: esquina (xy) y medida (zw), en píxeles
    float4 Im;      // del lienzo a la imagen de fondo: escala (xy) y desplazamiento (zw)
    float4 N;       // x: número de zonas vivas; y: velocidad de las corrientes; z: profundidad
    float4 Z[36];   // tres por zona: [x, y, radios] [coseno, seno, estilo, fuerza] [velocidad, latido]
    float4 E0;      // cantidad, tamaño, borde, suavidad
    float4 E1;      // lados, redondeo, tamaño final, rotación propia
    float4 E2;      // vida, dispersión, gravedad, turbulencia
    float4 E3;      // imán del ratón, zona de salida, tiempo desde el principio, giro en radianes
    float4 E4;      // tercer color; w: opacidad
    float4 E5;      // ancho y alto de 0 a 1; inclinación adelante y a un lado, en radianes
};
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; float2 px : TEXCOORD1; };
float2 Lienzo(float2 uv) { return (uv * T.zw - Cv.xy) / Cv.zw; }
