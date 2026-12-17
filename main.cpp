#include <iostream>
#include <cstdlib> 
#include <string>
#include <cstring>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>
#include "Usuario.h"
#include "funcionesGenerales.h"
#include "FuncionesInterfaz/Mediario.h"
#include  "FuncionesEntrega2/ConteoTexto.h"
#include  "FuncionesEntrega2/ConteoArchivo.h"
#include "FuncionesEntrega2/interpalindromo.h"
#include "FuncionesEntrega2/funcion.h"
#include "FuncionesEntrega3/IndiceInvertido.h"
#include "FuncionesEntrega4/EstadisticasJuego.h"
#include "FuncionesAdministrador/CargarUsuarios.h"
#include "FuncionesAdministrador/Config.h"
#include "FuncionesEntrega4/BuscadorSistOpe.h"

using namespace std;

static void ejecutarAnalisisRendimiento() {
    string rutaCoordinador = obtenerVariableEnv("PATH_ANALISIS_RENDIMIENTO");
    if (rutaCoordinador.empty()) {
        cerr << "[!] Falta la variable PATH_ANALISIS_RENDIMIENTO en .env o en el entorno." << endl;
        return;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("[!] Error al crear el proceso de analisis de rendimiento");
        return;
    }

    if (pid == 0) {
        execl(rutaCoordinador.c_str(), rutaCoordinador.c_str(), static_cast<char*>(nullptr));
        perror("[!] Error al ejecutar el coordinador de rendimiento");
        _exit(127);
    }

    int estado = 0;
    if (waitpid(pid, &estado, 0) < 0) {
        perror("[!] Error esperando al coordinador de rendimiento");
        return;
    }

    if (!WIFEXITED(estado) || WEXITSTATUS(estado) != 0) {
        cerr << "[!] El analisis de rendimiento finalizo con errores." << endl;
    }
}


int main(int argc, char* argv[]) {
    string usuario = "";
    string password = "";
    string archivoFile = "";
    vector<Usuario> listaUsuarios;
    CargarUsuarios(listaUsuarios);

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-u") == 0 && i + 1 < argc) {
            usuario = argv[i + 1];
            i++;
        } 
        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            password = argv[i + 1];
            i++;
        } 
        else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            archivoFile = argv[i + 1];
            i++;
        }
    }

    if (usuario.empty() || password.empty() || archivoFile.empty()) {
        cerr << "Error: Faltan argumentos obligatorios." << endl;
        cerr << "Uso: " << argv[0] << " -u <usuario> -p <password> -f <archivo>" << endl;
        return 1;
    }

    while (true) {
        size_t indiceUsuario = 0;

        
       while (indiceUsuario < listaUsuarios.size()){
          if(usuario == listaUsuarios[indiceUsuario].nombre && password == listaUsuarios[indiceUsuario].password) break;  
          indiceUsuario++;
        }  
        
        if(indiceUsuario >= listaUsuarios.size()){
          cout << "Error, usuario o contraseña incorrectos...";
          return 1;
        }
        
        cout << "\n--- MENU DE OPCIONES ---" << endl;
        cout << "--Usuario: " << usuario << "  --Perfil: " << listaUsuarios[indiceUsuario].perfil << endl;
        cout << "0. Salir" << endl;
        cout << "1. Gestionar Usuarios/Perfiles" << endl;
        cout << "2. Multiplicar Matrices" << endl;
        cout << "3. Juego" << endl;
        cout << "4. EsPalindromo" << endl;
        cout << "5. Funcion" << endl;
        cout << "6. Conteo sobre texto" << endl;
        cout << "7. Conteo sobre archivo" << endl;
        cout << "8. Crear indice invertido" << endl;
        cout << "9. Estadisticas del juego multiplayer" << endl;
        cout << "10. Analisis de rendimiento del indice invertido" << endl;
        cout << "11. Buscador SistOpe" << endl;
        
        cout << "Ingrese opcion: ";
        int opcion = verificarNumero();
        
        switch (opcion) {
            case 0:
                cout << "Saliendo del programa..." << endl;
                return 0;
                
            case 1:
                if (listaUsuarios[indiceUsuario].perfil == "ADMIN"){
                  mediario();
                  break;
                  }
                else{
                  cout << "Este usuario no tiene el perfil para ejecutar esta funcion..."  << endl;
                  break;
                }
                
            case 2: {
                string rutaA, rutaB, separador;
                int opcion;
                
                cout << "Desea seguir a ingresar las rutas (1 para seguir; 0 para volver): " << endl;
                cin >> opcion;
                if(opcion == 0) break;
 
                cout << "Ingrese la ruta absoluta del archivo A con el formato /home/archivo.txt : ";
                cin >> rutaA;
                cout << "Ingrese la ruta absoluta del archivo B: ";
                cin >> rutaB;
                cout << "Ingrese el caracter separador: ";
                cin >> separador;
                
                string comando = "./multi '" + rutaA + "' '" + rutaB + "' '" + separador + "'";
                
                cout << "\nEjecutando: " << comando << endl;
                int resultado = std::system(comando.c_str());
                
                if (resultado != 0) {
                    cout << "\n[!] Fallo la ejecucion del multiplicador." << endl;
                }
                break;
            }
            case 3:{
                int resultado = system("./cliente_juego");
                break;
            }
                
            case 4:
                interpalindromo();
                break;
                
            case 5:
                mainfuncion();
                break;
                
            case 6:
                ConteoSobreTexto(archivoFile, usuario, listaUsuarios[indiceUsuario].perfil );
                break;
                
            case 7:
               ConteoArchivo();
               break;

            case 8:
               CrearIndiceInvertido();
               break;

            case 9:
               EstadisticasJuego();
               break;

            case 10:
               ejecutarAnalisisRendimiento();
               break;
            case 11:
                ejecutarBuscadorSistOpe();
                break;
  
            default:
                cout << "Opcion no valida. Intente de nuevo." << endl;
                break;
        }
    }
    return 0;
}
