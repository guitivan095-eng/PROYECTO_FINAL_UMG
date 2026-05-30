#pragma once

#include <string>
#include "json.hpp"

using namespace std;

class Cliente {

public:

    int id;

    string nombre;

    string telefono;

    string direccion;
};

inline void to_json(nlohmann::json& j, const Cliente& c) {

    j = {

        {"id", c.id},
        {"nombre", c.nombre},
        {"telefono", c.telefono},
        {"direccion", c.direccion}
    };
}

inline void from_json(const nlohmann::json& j, Cliente& c) {

    j.at("id").get_to(c.id);

    j.at("nombre").get_to(c.nombre);

    j.at("telefono").get_to(c.telefono);

    j.at("direccion").get_to(c.direccion);
}