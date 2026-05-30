#ifndef PRODUCTO_H
#define PRODUCTO_H

#include <string>
#include "json.hpp"

using namespace std;
using json = nlohmann::ordered_json;

struct Producto {

    int id;
    string nombre;
    string categoria;
    float precio;
    int stock;

    friend void to_json(json& j, const Producto& p) {

        j = json{
            {"id", p.id},
            {"nombre", p.nombre},
            {"categoria", p.categoria},
            {"precio", p.precio},
            {"stock", p.stock}
        };
    }

    friend void from_json(const json& j, Producto& p) {

        if (j.contains("id"))
            j.at("id").get_to(p.id);

        if (j.contains("nombre"))
            j.at("nombre").get_to(p.nombre);

        if (j.contains("categoria"))
            j.at("categoria").get_to(p.categoria);

        if (j.contains("precio"))
            j.at("precio").get_to(p.precio);

        if (j.contains("stock"))
            j.at("stock").get_to(p.stock);
    }
};

#endif
