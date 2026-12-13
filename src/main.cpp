#include <Geode/Geode.hpp>
#include <Geode/modify/CCDirector.hpp>

using namespace geode::prelude;

// Fase de diagnostico del punto de presentacion Android.
// El metodo original se ejecuta exactamente una vez. No se toca el framebuffer,
// no se cambia el viewport, no se limpia la pantalla y no se intercepta el tacto.
// Esta prueba confirma que el hook post-draw se ejecuta sin alterar la imagen.
class $modify(GDDualPresentationProbe, CCDirector) {
    void drawScene() {
        CCDirector::drawScene();

        static bool reported = false;
        if (!reported) {
            reported = true;
            log::info(
                "GD Dual: hook post-draw de CCDirector::drawScene activo. "
                "El frame original se ha ejecutado una sola vez; "
                "composicion dividida aun desactivada."
            );
        }
    }
};

$on_mod(Loaded) {
    log::info("GD Dual: sonda segura del punto de presentacion cargada.");
}
