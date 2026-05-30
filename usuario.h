#pragma once

#include <string>
#include "json.hpp"

using namespace std;


class Usuario {

public:

    int id;

    string nombre;

    string usuario;

    string password;

    string rol;
};

inline void to_json(json& j, const Usuario& u) {

    j = {

        {"id", u.id},
        {"nombre", u.nombre},
        {"usuario", u.usuario},
        {"password", u.password},
        {"rol", u.rol}
    };
}

inline void from_json(const json& j, Usuario& u) {

    j.at("id").get_to(u.id);

    j.at("nombre").get_to(u.nombre);

    j.at("usuario").get_to(u.usuario);

    j.at("password").get_to(u.password);

    j.at("rol").get_to(u.rol);
}