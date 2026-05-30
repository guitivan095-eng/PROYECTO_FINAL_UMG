#include <iostream>    // Para usar cout y cerr (imprimir mensajes en consola)
#include <vector>      // Para usar vector (lista dinámica de productos y usuarios)
#include <fstream>     // Para leer y escribir archivos (guardar/cargar productos)
#include <algorithm>   // Para usar find_if (buscar elementos en el vector)
#include <mutex>       // Para usar mutex (evitar conflictos cuando hay múltiples peticiones al mismo tiempo)
#include "httplib.h"   // Librería externa para crear el servidor HTTP
#include "json.hpp"    // Librería externa para manejar datos en formato JSON
#include "producto.h"  // Estructura y funciones del objeto Producto
#include "usuario.h"   // Estructura y funciones del objeto Usuario
#include "cliente.h"
#include "venta.h"

using namespace std;
using namespace httplib;

// Base de datos en memoria: listas donde se guardan los productos y usuarios mientras el servidor está activo
vector<Producto> productos_db;
vector<Usuario> usuarios_db;
vector<Cliente> clientes_db;
vector<Venta> ventas_db;


// Contadores para asignar IDs únicos a cada producto y usuario nuevo
int proximo_id = 1;
int proximo_usuario_id = 1;
int proximo_cliente_id = 1;
int proximo_venta_id = 1;

// Mutex para proteger el acceso a la base de datos cuando hay varias peticiones al mismo tiempo
mutex db_mutex;

// Nombre del archivo donde se guardan los productos de forma permanente
const string archivo_datos = "productos.dat";
const string archivo_clientes = "clientes.dat";
const string archivo_ventas = "ventas.dat";

// ─── Guarda todos los productos en el archivo .dat en formato JSON ────────────
// Esta función se llama siempre con el mutex ya bloqueado, por eso no lo bloquea de nuevo
void guardar_productos_con_lock_adquirido() {
    json j_array = json::array(); // Crea un arreglo JSON vacío

    // Convierte cada producto del vector a JSON y lo agrega al arreglo
    for (const auto& p : productos_db) {
        j_array.push_back(p);
    }

    // Abre el archivo para escribir (sobreescribe el contenido anterior)
    ofstream archivo(archivo_datos);
    if (archivo.is_open()) {
        archivo << j_array.dump(4); // Escribe el JSON con formato legible (4 espacios de indentación)
        archivo.close();            // Cierra el archivo
    }
    else {
        cerr << "Error al abrir " << archivo_datos << " para escritura." << endl; // Muestra error si no pudo abrir el archivo
    }
}

// ─── Carga los productos guardados desde el archivo al iniciar el servidor ────
void cargar_productos() {
    lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para que nadie más acceda a la BD mientras cargamos

    ifstream archivo(archivo_datos); // Intenta abrir el archivo de datos
    if (archivo.is_open()) {
        try {
            json j_array_leido;
            archivo >> j_array_leido; // Lee todo el contenido del archivo y lo convierte a JSON

            if (j_array_leido.is_array()) { // Verifica que el contenido sea un arreglo JSON
                for (const auto& j_producto : j_array_leido) {
                    Producto p = j_producto.get<Producto>(); // Convierte cada objeto JSON a un objeto Producto
                    productos_db.push_back(p);               // Lo agrega al vector de productos en memoria

                    // Actualiza el contador de IDs para que el próximo ID sea mayor al más alto existente
                    if (p.id >= proximo_id) {
                        proximo_id = p.id + 1;
                    }
                }
            }
            std::cout << "Productos cargados desde " << archivo_datos << endl;
        }
        catch (json::parse_error& e) {
            cerr << "Error al parsear JSON desde " << archivo_datos << ": " << e.what() << endl; // Error si el JSON está mal formado
        }
        catch (json::type_error& e) {
            cerr << "Error de tipo JSON desde " << archivo_datos << ": " << e.what() << endl; // Error si un campo tiene el tipo incorrecto
        }
        archivo.close(); // Cierra el archivo después de leerlo
    }
    else {
        std::cout << "No se encontró " << archivo_datos << ". Se iniciará con una base de datos vacía." << endl;
    }

    // Asegura que proximo_id siempre sea válido (al menos 1, y mayor que cualquier ID existente)
    if (productos_db.empty() && proximo_id < 1) {
        proximo_id = 1;
    }
    else if (!productos_db.empty()) {
        int max_id = 0;
        for (const auto& p : productos_db) {
            if (p.id > max_id) max_id = p.id; // Encuentra el ID más alto entre todos los productos
        }
        if (proximo_id <= max_id) {
            proximo_id = max_id + 1; // El próximo ID será uno más que el más alto encontrado
        }
    }
}

// ─── Guarda clientes ─────────────────────────────
void guardar_clientes() {

    nlohmann::json j_array = nlohmann::json::array();

    for (const auto& c : clientes_db) {

        j_array.push_back({

            {"id", c.id},
            {"nombre", c.nombre},
            {"telefono", c.telefono},
            {"direccion", c.direccion}
            });
    }

    ofstream archivo(archivo_clientes);

    if (archivo.is_open()) {

        archivo << j_array.dump(4);

        archivo.close();
    }
}

void guardar_ventas() {

    nlohmann::json j = nlohmann::json::array();

    for (const auto& v : ventas_db) {

        j.push_back(v);
    }

    ofstream archivo(archivo_ventas);

    if (archivo.is_open()) {

        archivo << j.dump(4);

        archivo.close();
    }
}


// ─── Carga clientes ─────────────────────────────
void cargar_clientes() {

    ifstream archivo(archivo_clientes);

    if (archivo.is_open()) {

        nlohmann::json j_array;

        archivo >> j_array;

        clientes_db.clear();

        for (const auto& item : j_array) {

            Cliente c;

            c.id = item["id"];

            c.nombre = item["nombre"];

            c.telefono = item["telefono"];

            c.direccion = item["direccion"];

            clientes_db.push_back(c);

            if (c.id >= proximo_cliente_id) {

                proximo_cliente_id = c.id + 1;
            }
        }

        archivo.close();
    }
}

void cargar_ventas() {

    ifstream archivo(archivo_ventas);

    if (archivo.is_open()) {

        nlohmann::json j;

        archivo >> j;

        ventas_db.clear();

        for (const auto& item : j) {

            Venta v = item.get<Venta>();

            ventas_db.push_back(v);

            if (v.id >= proximo_venta_id) {

                proximo_venta_id = v.id + 1;
            }
        }

        archivo.close();
    }
}


int main(void) {
    Server svr; // Crea el objeto servidor HTTP

    // ─── Crea el usuario administrador por defecto ────────────────────────────
    Usuario admin;
    admin.id = 1;
    admin.nombre = "Administrador";
    admin.usuario = "admin";
    admin.password = "1234";
    admin.rol = "administrador";
    usuarios_db.push_back(admin); // Lo agrega a la lista de usuarios en memoria

    cargar_productos(); // Carga los productos guardados desde el archivo al iniciar
    cargar_clientes();
    cargar_ventas();

    // =========================================================================
    // RUTAS DE PÁGINAS HTML
    // =========================================================================

    // GET "/" → Devuelve login.html (página de entrada al sistema)
    svr.Get("/", [](const Request& req, Response& res) {
        ifstream archivo("login.html"); // Intenta abrir el archivo login.html
        if (!archivo.is_open()) {
            res.status = 404;                                          // Si no lo encuentra, responde con error 404
            res.set_content("No se encontro login.html", "text/plain");
            return;
        }
        // Lee todo el contenido del archivo HTML como texto
        string contenido((istreambuf_iterator<char>(archivo)),
            istreambuf_iterator<char>());
        res.set_content(contenido, "text/html"); // Envía el HTML al navegador
        });

    // GET "/dashboard" → Devuelve ingex.html (página principal después del login)
    svr.Get("/dashboard", [](const Request& req, Response& res) {
        ifstream archivo("ingex.html"); // Intenta abrir el archivo ingex.html
        if (!archivo.is_open()) {
            res.status = 404;                                           // Si no lo encuentra, responde con error 404
            res.set_content("No se encontro ingex.html", "text/plain");
            return;
        }
        // Lee todo el contenido del archivo HTML como texto
        string contenido((istreambuf_iterator<char>(archivo)),
            istreambuf_iterator<char>());
        res.set_content(contenido, "text/html"); // Envía el HTML al navegador
        });

    // =========================================================================
    // RUTAS DE ARCHIVOS ESTÁTICOS (CSS / JS)
    // =========================================================================

    // GET "/estilos.css" → Devuelve el archivo de estilos CSS
    svr.Get("/estilos.css", [](const Request& req, Response& res) {
        ifstream archivo("estilos.css");
        if (!archivo.is_open()) {
            res.status = 404;
            res.set_content("No se encontro estilos.css", "text/plain");
            return;
        }
        string contenido((istreambuf_iterator<char>(archivo)),
            istreambuf_iterator<char>());
        res.set_content(contenido, "text/css"); // Indica al navegador que es un archivo CSS
        });

    // GET "/app.js" → Devuelve el archivo JavaScript de la página principal
    svr.Get("/app.js", [](const Request& req, Response& res) {
        ifstream archivo("app.js");
        if (!archivo.is_open()) {
            res.status = 404;
            res.set_content("No se encontro app.js", "text/plain");
            return;
        }
        string contenido((istreambuf_iterator<char>(archivo)),
            istreambuf_iterator<char>());
        res.set_content(contenido, "application/javascript"); // Indica al navegador que es un archivo JavaScript
        });

    // GET "/login.js" → Devuelve el archivo JavaScript del login
    svr.Get("/login.js", [](const Request& req, Response& res) {
        ifstream archivo("login.js");
        if (!archivo.is_open()) {
            res.status = 404;
            res.set_content("No se encontro login.js", "text/plain");
            return;
        }
        string contenido((istreambuf_iterator<char>(archivo)),
            istreambuf_iterator<char>());
        res.set_content(contenido, "application/javascript"); // Indica al navegador que es un archivo JavaScript
        });

    // =========================================================================
    // CORS - OPTIONS
    // =========================================================================

    // OPTIONS ".*" → Responde a las peticiones preflight de CORS (el navegador las hace antes de POST/PUT/DELETE)
    svr.Options(R"(.*)", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");                            // Permite peticiones desde cualquier origen
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS"); // Métodos HTTP permitidos
        res.set_header("Access-Control-Allow-Headers", "Content-Type");                // Cabeceras permitidas
        res.status = 204; // 204 No Content: respuesta exitosa sin cuerpo
        });

    // =========================================================================
    // ENDPOINT LOGIN
    // =========================================================================

    // POST "/login" → Verifica las credenciales del usuario
    svr.Post("/login", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {
            json j = json::parse(req.body);        // Convierte el cuerpo de la petición de texto JSON a objeto
            string usuario = j["usuario"];          // Extrae el campo "usuario" del JSON
            string password = j["password"];        // Extrae el campo "password" del JSON

            // Recorre la lista de usuarios buscando uno que coincida con las credenciales
            for (auto& u : usuarios_db) {
                if (u.usuario == usuario && u.password == password) {
                    // Si las credenciales son correctas, responde con los datos del usuario
                    json respuesta = {
                        {"mensaje", "Login correcto"},
                        {"rol", u.rol},
                        {"nombre", u.nombre}
                    };
                    res.set_content(respuesta.dump(4), "application/json");
                    return; // Termina la función, no sigue buscando
                }
            }

            // Si ningún usuario coincidió, responde con error 401 (no autorizado)
            res.status = 401;
            res.set_content("Usuario o contraseña incorrectos", "text/plain");
        }
        catch (...) {
            // Si ocurrió cualquier error inesperado, responde con error 500
            res.status = 500;
            res.set_content("Error en login", "text/plain");
        }
        });

    // =========================================================================
    // ENDPOINTS CRUD DE PRODUCTOS
    // =========================================================================

    // POST "/producto" → Crea un nuevo producto y lo guarda
    svr.Post("/producto", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {
            json j_body = json::parse(req.body); // Convierte el cuerpo de la petición a JSON
            Producto p_nuevo;                    // Crea un objeto Producto vacío para llenarlo

            // Valida que el JSON tenga todos los campos obligatorios
            if (!j_body.contains("nombre") ||
                !j_body.contains("categoria") ||
                !j_body.contains("precio") ||
                !j_body.contains("stock"))
            {
                res.status = 400; // 400 Bad Request: le faltan datos a la petición
                res.set_content(
                    "Faltan campos obligatorios: nombre, categoria, precio, stock",
                    "text/plain; charset=utf-8"
                );
                return;
            }

            from_json(j_body, p_nuevo); // Llena el objeto Producto con los datos del JSON

            lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para acceso seguro a la BD
            p_nuevo.id = proximo_id++;        // Asigna un ID único y aumenta el contador para el siguiente
            productos_db.push_back(p_nuevo);  // Agrega el nuevo producto al vector en memoria
            guardar_productos_con_lock_adquirido(); // Guarda todos los productos en el archivo

            json j_respuesta = p_nuevo;  // Convierte el producto creado a JSON para devolverlo
            res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            res.status = 201; // 201 Created: el recurso fue creado exitosamente
        }
        catch (json::parse_error& e) {
            res.status = 400;
            res.set_content("JSON mal formado: " + string(e.what()), "text/plain; charset=utf-8");
        }
        catch (json::type_error& e) {
            res.status = 400;
            res.set_content("Error en el tipo de datos del JSON o campo faltante: " + string(e.what()), "text/plain; charset=utf-8");
        }
        catch (const exception& e) {
            res.status = 500;
            res.set_content("Error interno del servidor: " + string(e.what()), "text/plain; charset=utf-8");
        }
        });

    // GET "/productos" → Devuelve la lista completa de todos los productos
    svr.Get("/productos", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        lock_guard<mutex> lock(db_mutex);          // Bloquea el mutex para leer la BD de forma segura
        json j_array_respuesta = productos_db;     // Convierte todo el vector de productos a JSON
        res.set_content(j_array_respuesta.dump(4), "application/json; charset=utf-8"); // Envía la lista como respuesta
        });

    // GET "/producto/{id}" → Devuelve un producto específico buscándolo por su ID
    svr.Get(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_producto = stoi(req.matches[1].str()); // Extrae el ID de la URL y lo convierte a entero

        lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para leer de forma segura

        // Busca en el vector el producto cuyo ID coincida con el solicitado
        auto it = find_if(productos_db.begin(), productos_db.end(),
            [id_producto](const Producto& p) { return p.id == id_producto; });

        if (it != productos_db.end()) {
            // Si lo encontró, lo convierte a JSON y lo devuelve
            json j_producto_respuesta = *it;
            res.set_content(j_producto_respuesta.dump(4), "application/json; charset=utf-8");
        }
        else {
            // Si no lo encontró, responde con error 404
            res.status = 404;
            res.set_content("Producto no encontrado", "text/plain; charset=utf-8");
        }
        });

    // PUT "/producto/{id}" → Actualiza los datos de un producto existente por su ID
    svr.Put(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_producto = stoi(req.matches[1].str()); // Extrae el ID de la URL

        try {
            json j_actualizacion = json::parse(req.body); // Convierte el cuerpo de la petición a JSON

            lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para modificar la BD de forma segura

            // Busca el producto con el ID recibido
            auto it = find_if(productos_db.begin(), productos_db.end(),
                [id_producto](const Producto& v) { return v.id == id_producto; });

            if (it != productos_db.end()) {
                // Actualiza solo los campos que vengan en el JSON (los demás quedan igual)
                if (j_actualizacion.contains("nombre"))    it->nombre = j_actualizacion["nombre"].get<string>();
                if (j_actualizacion.contains("categoria")) it->categoria = j_actualizacion["categoria"].get<string>();
                if (j_actualizacion.contains("precio"))    it->precio = j_actualizacion["precio"].get<float>();
                if (j_actualizacion.contains("stock"))     it->stock = j_actualizacion["stock"].get<int>();

                guardar_productos_con_lock_adquirido(); // Guarda los cambios en el archivo

                json j_respuesta = *it; // Devuelve el producto ya actualizado
                res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            }
            else {
                res.status = 404;
                res.set_content("Producto no encontrado", "text/plain; charset=utf-8");
            }
        }
        catch (json::parse_error& e) {
            res.status = 400;
            res.set_content("JSON mal formado: " + string(e.what()), "text/plain; charset=utf-8");
        }
        catch (json::type_error& e) {
            res.status = 400;
            res.set_content("Error en el tipo de datos del JSON o campo faltante: " + string(e.what()), "text/plain; charset=utf-8");
        }
        catch (const exception& e) {
            res.status = 500;
            res.set_content("Error interno del servidor: " + string(e.what()), "text/plain; charset=utf-8");
        }
        });

    // DELETE "/producto/{id}" → Elimina un producto de la lista por su ID
    svr.Delete(R"(/producto/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_producto = stoi(req.matches[1].str()); // Extrae el ID de la URL

        lock_guard<mutex> lock(db_mutex); // Bloquea el mutex para modificar la BD de forma segura

        // Busca el producto con el ID recibido
        auto it = find_if(productos_db.begin(), productos_db.end(),
            [id_producto](const Producto& v) { return v.id == id_producto; });

        if (it != productos_db.end()) {
            productos_db.erase(it);                 // Elimina el producto del vector en memoria
            guardar_productos_con_lock_adquirido(); // Guarda los cambios en el archivo
            res.status = 204;                       // 204 No Content: eliminación exitosa, sin cuerpo de respuesta
        }
        else {
            res.status = 404;
            res.set_content("Producto no encontrado", "text/plain; charset=utf-8");
        }

        });

    svr.Post("/cliente", [&](const Request& req, Response& res) {

        res.set_header("Access-Control-Allow-Origin", "*");

        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {

            auto j = nlohmann::json::parse(req.body);

            Cliente c;

            c.id = proximo_cliente_id++;

            c.nombre = j["nombre"];

            c.telefono = j["telefono"];

            c.direccion = j["direccion"];

            clientes_db.push_back(c);

            guardar_clientes();

            nlohmann::json respuesta = {

                {"id", c.id},
                {"nombre", c.nombre},
                {"telefono", c.telefono},
                {"direccion", c.direccion}
            };

            res.set_content(respuesta.dump(4), "application/json");

        }
        catch (...) {

            res.status = 500;

            res.set_content("Error al crear cliente", "text/plain");
        }
        });

    svr.Get("/clientes", [&](const Request& req, Response& res) {

        res.set_header("Access-Control-Allow-Origin", "*");

        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        nlohmann::json j = nlohmann::json::array();

        for (auto& c : clientes_db) {

            j.push_back({

     {"id", c.id},
     {"nombre", c.nombre},
     {"telefono", c.telefono},
     {"direccion", c.direccion}
                });
        }

        res.set_content(j.dump(4), "application/json");
        });

    svr.Delete(R"(/cliente/(\d+))", [&](const Request& req, Response& res) {

        res.set_header("Access-Control-Allow-Origin", "*");

        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id = stoi(req.matches[1]);

        auto it = remove_if(clientes_db.begin(), clientes_db.end(),

            [id](const Cliente& c) {

                return c.id == id;
            });

        if (it != clientes_db.end()) {

            clientes_db.erase(it, clientes_db.end());

            guardar_clientes();

            res.set_content("Cliente eliminado", "text/plain");

        }
        else {

            res.status = 404;

            res.set_content("Cliente no encontrado", "text/plain");
        }
        });

    svr.Put(R"(/cliente/(\d+))", [&](const Request& req, Response& res) {

        res.set_header("Access-Control-Allow-Origin", "*");

        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id = stoi(req.matches[1]);

        auto it = find_if(clientes_db.begin(), clientes_db.end(),

            [id](const Cliente& c) {

                return c.id == id;
            });

        if (it != clientes_db.end()) {

            auto j = nlohmann::json::parse(req.body);

            if (j.contains("nombre"))
                it->nombre = j["nombre"];

            if (j.contains("telefono"))
                it->telefono = j["telefono"];

            if (j.contains("direccion"))
                it->direccion = j["direccion"];

            guardar_clientes();

            nlohmann::json respuesta = {

                {"id", it->id},
                {"nombre", it->nombre},
                {"telefono", it->telefono},
                {"direccion", it->direccion}
            };

            res.set_content(respuesta.dump(4), "application/json");

        }
        else {

            res.status = 404;

            res.set_content("Cliente no encontrado", "text/plain");
        }
        });

    svr.Post("/venta", [&](const Request& req, Response& res) {

        res.set_header("Access-Control-Allow-Origin", "*");

        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {

            auto j = nlohmann::json::parse(req.body);

            Venta v;

            v.id = proximo_venta_id++;

            v.id_cliente = j["id_cliente"];

            v.id_producto = j["id_producto"];

            v.cliente = j["cliente"];

            v.producto = j["producto"];

            v.cantidad = j["cantidad"];

            v.precio = j["precio"];

            v.total = v.cantidad * v.precio;

            // BUSCAR PRODUCTO
            auto it = find_if(productos_db.begin(), productos_db.end(),

                [&](const Producto& p) {

                    return p.id == v.id_producto;
                });

            if (it == productos_db.end()) {

                res.status = 404;

                res.set_content("Producto no encontrado", "text/plain");

                return;
            }

            // VALIDAR STOCK
            if (it->stock < v.cantidad) {

                res.status = 400;

                res.set_content("Stock insuficiente", "text/plain");

                return;
            }

            // DESCONTAR STOCK
            it->stock -= v.cantidad;

            cout << "Stock nuevo: " << it->stock << endl;

            ventas_db.push_back(v);

            guardar_ventas();

            guardar_productos_con_lock_adquirido();

            nlohmann::json respuesta = v;

            res.set_content(respuesta.dump(4), "application/json");

        }
        catch (...) {

            res.status = 500;

            res.set_content("Error al crear venta", "text/plain");
        }
        });

    svr.Get("/ventas", [&](const Request& req, Response& res) {

    res.set_header("Access-Control-Allow-Origin", "*");

    res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");

    res.set_header("Access-Control-Allow-Headers", "Content-Type");

    nlohmann::json j = nlohmann::json::array();

    for (auto& v : ventas_db) {

        j.push_back({

            {"id", v.id},
            {"id_cliente", v.id_cliente},
            {"id_producto", v.id_producto},
            {"cliente", v.cliente},
            {"producto", v.producto},
            {"cantidad", v.cantidad},
            {"precio", v.precio},
            {"total", v.total}
        });
    }

    res.set_content(j.dump(4), "application/json");
});

    // Muestra en consola las URLs disponibles al iniciar el servidor
    std::cout << "Servidor iniciando en http://localhost:8080" << endl;
   

    svr.listen("0.0.0.0", 8080); // Inicia el servidor escuchando en todas las interfaces de red en el puerto 8080

    return 0; // Fin del programa (en la práctica nunca llega aquí porque el servidor corre indefinidamente)
}