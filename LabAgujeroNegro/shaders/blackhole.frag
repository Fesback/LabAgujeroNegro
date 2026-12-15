#version 450 core

in vec2 vUV;
out vec4 FragColor;

uniform vec2 uResolution;
uniform vec3 uCamPos;
uniform vec3 uCamForward;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform float uTanFov;
uniform sampler2D  uStarMap;
uniform float uExposicion;
uniform bool uCurvatura;
uniform int uMaxPasos;
uniform float uFactorPaso;
uniform bool uDepurar;
uniform bool uDisco;
uniform float uRadioExterno;
uniform float uTempInterna;
uniform float uBrilloDisco;


const float PI = 3.14159265359;
const float RS = 1.0;
const float R_INTERNO = 3.0 * RS;
const int LIMITE_PASOS = 1500;


//Aceleracion gravitttacional efectiva de un foton (c=1)
// a = -(3/2) * RS * h^2 * pos / |pos|^5

vec3 aceleracion(vec3 pos, float h2)
{
	float r2 = dot(pos, pos);
	float r = sqrt(r2);
	return -1.5 * RS * h2 * pos / (r2 * r2 * r);
}


//temperatura (kelvin) -> color rgb aproximado de cuerpo negro
vec3 cuerpoNegro(float kelvin)
{
    float t = clamp(kelvin, 1000.0, 40000.0) / 100.0;
    vec3 c;
    c.r = (t <= 66.0) ? 1.0
        : 1.292936 * pow(max(t - 60.0, 1.0), -0.1332047);
    c.g = (t <= 66.0) ? 0.390082 * log(t) - 0.631841
        : 1.129891 * pow(max(t - 60.0, 1.0), -0.0755148);
    c.b = (t >= 66.0) ? 1.0
        : ((t <= 19.0) ? 0.0 : 0.543207 * log(t - 10.0) - 1.196254);
    return clamp(c, 0.0, 1.0);
}


void main() 
{
	vec2 p = (gl_FragCoord.xy - 0.5 * uResolution) / uResolution.y;	

	vec3 ro = uCamPos;
	vec3 rd = normalize(uCamForward + (p.x * uCamRight + p.y * uCamUp) * 2.0 * uTanFov);


	// Direccion inicial del rayo
	// con curvatura se pasa del marco del observador estatico a coordenadas de Schwarzschild: cimponente radial se escala por sqrt (1 - RS/D)
	vec3 vel = rd;
	if (uCurvatura) {
		float D = length(ro);
		vec3 radial = ro / D;
		vec3 vr = radial * dot(rd, radial);
		vec3 vt = rd - vr;
		float f = max(1.0 - RS / D, 0.0001);
		vel = normalize(vr * sqrt(f) + vt);
	}


	// Bucle de marcha del rayo
	vec3 pos = ro;
	vec3 hv = cross(pos, vel);
	float h2 = dot(hv, hv);
	bool escapo = false;
	bool cayo = false;
	bool tocoDisco = false;
	vec3 colorDisco = vec3(0.0);
	float rEscape = max(2.0 * length(ro), 30.0);

	for (int i = 0; i < LIMITE_PASOS; i++)
	{

		if (i >= uMaxPasos) break;

		float r = length(pos);

		if(r < RS) {
			cayo = true;
			break;
		}

		if (r > rEscape && dot(pos, vel) > 0.0) {
			escapo = true;
			break;
		}

		vec3 anterior = pos;
		float dt = clamp(0.05 * r, 0.03, 4.0);

		if (uCurvatura) {
			vec3 k1x = vel;
			vec3 k1v = aceleracion(pos, h2);

			vec3 k2x = vel + 0.5 * dt * k1v;
			vec3 k2v = aceleracion(pos + 0.5 * dt * k1x, h2);

			vec3 k3x = vel + 0.5 * dt * k2v;
			vec3 k3v = aceleracion(pos + 0.5 * dt * k2x, h2);

			vec3 k4x = vel + dt * k3v;
			vec3 k4v = aceleracion(pos + dt * k3x, h2);

			pos += (dt / 6.0) * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
			vel += (dt / 6.0) * (k1v + 2.0 * k2v + 2.0 * k3v + k4v);
		} else {
			pos += vel * dt;
		}	
	

	// Cruce del plano ecuatorial (y = 0)
	if (uDisco && anterior.y * pos.y < 0.0) {
            float s      = anterior.y / (anterior.y - pos.y);
            vec3  punto  = mix(anterior, pos, s);
            float rPunto = length(punto);

            if (rPunto >= R_INTERNO && rPunto <= uRadioExterno) {
                float T     = uTempInterna * pow(rPunto / R_INTERNO, -0.75);
                float flujo = pow(R_INTERNO / rPunto, 3.0);      // proporcional a T^4
                colorDisco  = cuerpoNegro(T) * flujo * uBrilloDisco;
                tocoDisco   = true;
                break;
            }
        }
    }

	bool agotado = !escapo && !cayo;


	// COLOR
	// Direccion FINAL del rayo = tangente de su trayectoria al escapar
	vec3 dir = normalize(vel);

	float lon = atan(dir.z, dir.x);
	float lat = asin(clamp(dir.y, -1.0, 1.0));
	vec2 uv = vec2(lon / (2.0 * PI) + 0.5, lat / PI + 0.5);

	//truco de la costura
	vec2 uvB = vec2(fract(uv.x + 0.5) - 0.5, uv.y);
	vec2 ddx = (fwidth(uv.x) < fwidth(uvB.x)) ? dFdx(uv) : dFdx(uvB);
	vec2 ddy = (fwidth(uv.x) < fwidth(uvB.x)) ? dFdy(uv) : dFdy(uvB);

	vec3 col;
	if(tocoDisco) {
		col = 1.0 - exp(-colorDisco);
	} else if (escapo) {
		col = textureGrad(uStarMap, uv, ddx, ddy).rgb * uExposicion;
	} else if (agotado && uDepurar) {
		col = vec3(0.9, 0.1, 0.1);
	} else {
		col = vec3(0.0);
	}
	FragColor = vec4(col, 1.0);	
}