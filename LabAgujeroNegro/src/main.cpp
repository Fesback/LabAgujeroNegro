#include <glad/glad.h>
#include <GLFW/glfw3.h>	
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include "Camera.h"
#include "Texture.h"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <cmath>




//------------- Utilidades de shaders ----------------

static std::string leerArchivo(const std::string& ruta)
{
	std::ifstream f(ruta);
	if (!f) {
		std::cerr << "No se pudo abrir: " << ruta << "\n";
		return "";
	}

	std::stringstream ss;
	ss << f.rdbuf();
	return ss.str();	
}


static GLuint compilarShader(GLenum tipo, const std::string& fuente)
{
	GLuint id = glCreateShader(tipo);
	const char* src = fuente.c_str();
	glShaderSource(id, 1, &src, nullptr);
	glCompileShader(id);

	GLint ok = 0;
	glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetShaderInfoLog(id, sizeof(log), nullptr, log);
		std::cerr << "Errror compilando shader:\n" << log << "\n";
	}
	return id;
}

static GLuint crearPrograma(const std::string& rutaVert, const std::string& rutaFrag)
{
	GLuint vs = compilarShader(GL_VERTEX_SHADER, leerArchivo(rutaVert));
	GLuint fs = compilarShader(GL_FRAGMENT_SHADER, leerArchivo(rutaFrag));	

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);

	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
		std::cerr << "Error enlazando programa:\n" << log << "\n";
	}

	glDeleteShader(vs);
	glDeleteShader(fs);
	return prog;
}

// envia un vec3 de GLM a un uniform del sahder
static void enviarVec3(GLuint programa, const char* nombre, const glm::vec3& v)
{
	glUniform3f(glGetUniformLocation(programa, nombre), v.x, v.y, v.z);
}

int main() 
{

	// inicio glfw
	if (!glfwInit()) {
		std::cerr << "No se pudo iniciar GLFW\n";
		return -1;
	}


	// pedimos contexto opengl en perfil core
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);


	// creamos ventana
	GLFWwindow* ventana = glfwCreateWindow(1280, 720, "Laboratorio de Agujero Negro", nullptr, nullptr);
	if (!ventana) {
		std::cerr << "No se pudo crear la centana\n";
		glfwTerminate();
		return -1;
	}

	glfwMakeContextCurrent(ventana);
	glfwSwapInterval(1); // esto sincroniza con el moni

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
		std::cerr << "No se pudo cargar GLAD\n";
		return -1;
	}

	std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n";
	std::cout << "GPU: " << glGetString(GL_RENDERER) << "\n";

	//Dear gui
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui_ImplGlfw_InitForOpenGL(ventana, true);
	ImGui_ImplOpenGL3_Init("#version  450");

	GLuint programa = crearPrograma("shaders/fullscreen.vert", "shaders/blackhole.frag");
	GLuint vao;
	glGenVertexArrays(1, &vao);

	CamaraOrbital camara;
	GLuint texEstrellas = cargarTextura("assets/starmap_2020_4k.png");
	float exposicion = 1.0f;
	bool curvatura = true;

	int  maxPasos = 500;
	float factorPaso = 0.05f;
	bool depurar = false;
	bool mostrarTeorico = false;
	bool disco = true;
	float radioExterno = 12.0f;
	float tempInterna = 9000.0f;
	float brilloDisco = 6.0f;

	while (!glfwWindowShouldClose(ventana))
	{
		glfwPollEvents();
		if (glfwGetKey(ventana, GLFW_KEY_ESCAPE) == GLFW_PRESS)
			glfwSetWindowShouldClose(ventana, true);

		glClearColor(0.2f, 0.2f, 0.8f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		int ancho, alto;
		glfwGetFramebufferSize(ventana, &ancho, &alto);
		if (ancho == 0 || alto == 0) continue;
		glViewport(0, 0, ancho, alto);

		//inicio del cuadro de interfaz
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();


		//entrada de mouse en caso el cursor NO este sobre el panel
		ImGuiIO& io = ImGui::GetIO();
		if (!io.WantCaptureMouse) {
			if (io.MouseDown[0])
				camara.rotar(io.MouseDelta.x, io.MouseDelta.y);
			if (io.MouseWheel != 0.0f)
				camara.acercar(io.MouseWheel);
		}

		// Prediccion teorica del radio de la sombra (para validar)
		float Dcam = camara.distancia;
		float sinA = (2.598076f / Dcam) * std::sqrt(1.0f - 1.0f / Dcam);
		bool sombraValida = (sinA < 0.99f);
		float pRad = 0.0f;
		if (sombraValida) {
			float tanA = sinA / std::sqrt(1.0f - sinA * sinA);
			pRad = tanA / (2.0f * camara.tanMedioFov());
		}


		//Panel de control
		ImGui::Begin("Panel de control");
		ImGui::Text("FPS: %.1f", io.Framerate);
		ImGui::Separator();
		ImGui::Text("Arrastra con el mouse: girar");
		ImGui::Text("Rieda: acercar / alejar");
		ImGui::SliderFloat("Distancia", &camara.distancia, 1.5f, 100.0f);
		ImGui::SliderFloat("Campo de vision", &camara.fov, 30.0f, 120.0f);
		ImGui::SliderFloat("Exoisicion de fondo", &exposicion, 0.1f, 4.0f);
		ImGui::Checkbox("Curvatura (relatividad general)", &curvatura);
		ImGui::SliderInt("Passos maximos", &maxPasos, 50, 1500);
		ImGui::SliderFloat("Tamano de paso", &factorPaso, 0.01f, 0.2f);
		ImGui::Checkbox("Marcar rayos sin terminar (rojo)", &depurar);

		ImGui::Separator();
		ImGui::Text("Disco de acrecion");
		ImGui::Checkbox("Mostrar disco", &disco);
		ImGui::SliderFloat("Radio externo (rs)", &radioExterno, 4.0f, 25.0f);
		ImGui::SliderFloat("Temperatura interna (K)", &tempInterna, 3000.0f, 30000.0f);
		ImGui::SliderFloat("Brillo del disco", &brilloDisco, 0.5f, 20.0f);

		ImGui::Separator();
		ImGui::Text("Validacion");
		ImGui::Text("Framebuffer: %d x %d", ancho, alto);
		ImGui::Checkbox("Circulo teorico de la sombra", &mostrarTeorico);
		if (sombraValida)
			ImGui::Text("Radio teorico: %.1f px", pRad * alto);
		else
			ImGui::Text("Radio teorico: no aplica (camara muy cerca)");

		if (ImGui::Button("Reiniciar camara"))
			camara.reiniciar();
		ImGui::End();

		if (mostrarTeorico && sombraValida) {
			ImVec2 centro(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
			ImGui::GetForegroundDrawList()->AddCircle(
				centro, pRad * io.DisplaySize.y, IM_COL32(0, 255, 120, 255), 128, 1.5f);
		}

		// Escena


		glUseProgram(programa);
		glUniform2f(glGetUniformLocation(programa, "uResolution"), (float)ancho, (float)alto);
		enviarVec3(programa, "uCamPos", camara.posicion());
		enviarVec3(programa, "uCamForward", camara.adelante());
		enviarVec3(programa, "uCamRight", camara.derecha());
		enviarVec3(programa, "uCamUp", camara.arriba());
		glUniform1f(glGetUniformLocation(programa, "uTanFov"), camara.tanMedioFov());
		glUniform1f(glGetUniformLocation(programa, "uExposicion"), exposicion);
		glUniform1i(glGetUniformLocation(programa, "uCurvatura"), curvatura ? 1 : 0);
		glUniform1i(glGetUniformLocation(programa, "uMaxPasos"), maxPasos);
		glUniform1f(glGetUniformLocation(programa, "uFactorPaso"), factorPaso);
		glUniform1i(glGetUniformLocation(programa, "uDepurar"), depurar ? 1 : 0);
		glUniform1i(glGetUniformLocation(programa, "uDisco"), disco ? 1 : 0);
		glUniform1f(glGetUniformLocation(programa, "uRadioExterno"), radioExterno);
		glUniform1f(glGetUniformLocation(programa, "uTempInterna"), tempInterna);
		glUniform1f(glGetUniformLocation(programa, "uBrilloDisco"), brilloDisco);

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texEstrellas);
		glUniform1i(glGetUniformLocation(programa, "uStarMap"), 0);

		glBindVertexArray(vao);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		//Interfaz encima de la escena
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		glfwSwapBuffers(ventana);


	
	}


	//limpiamos
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glDeleteTextures(1, &texEstrellas);
	glDeleteVertexArrays(1, &vao);
	glDeleteProgram(programa);
	glfwDestroyWindow(ventana);
	glfwTerminate();
	return 0;


}