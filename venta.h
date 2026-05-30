#pragma once

#include <string>
#include "json.hpp"

using namespace std;


struct Venta {

    int id;
    int id_cliente;
    int id_producto;

    string cliente;
    string producto;

    int cantidad;

    float precio;

    float total;
};

// JSON → Venta
inline void from_json(const nlohmann::json& j, Venta& v) {

    j.at("id_cliente").get_to(v.id_cliente);

    j.at("id_producto").get_to(v.id_producto);

    j.at("cliente").get_to(v.cliente);

    j.at("producto").get_to(v.producto);

    j.at("cantidad").get_to(v.cantidad);

    j.at("precio").get_to(v.precio);

    j.at("total").get_to(v.total);
}

// Venta → JSON
inline void to_json(nlohmann::json& j, const Venta& v) {

    j = json{

        {"id", v.id},
        {"id_cliente", v.id_cliente},
        {"id_producto", v.id_producto},
        {"cliente", v.cliente},
        {"producto", v.producto},
        {"cantidad", v.cantidad},
        {"precio", v.precio},
        {"total", v.total}
    };
}