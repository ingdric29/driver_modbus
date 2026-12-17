# MailCheck 1.0.0 · AutoMonitor 1.4.0

## 1. Arquitectura
Se conserva bin/automonitor-mailcheck con un proceso C++11 independiente.
Se conserva --server con URL, IPv6 entre corchetes, --config, --ports y --timeout.
Sin argumentos se abre el menú. Los scripts deben usar --check.
El lector INI del driver determina la última sección ordenada. Se omiten
los valores predeterminados privados del driver. La configuración es de solo lectura.
El motor usa libcurl con TLS verificado. El diagnóstico ejecuta EHLO mediante CONNECT_ONLY.
AUTH requiere confirmación SMTP 235. Solo --send habilita el envío.
Se registran categorías, tiempos y capacidades conocidas, nunca conversaciones SMTP.
Las pruebas requieren servidores locales, certificados temporales y datos ficticios.

## 2. Implementa diagnóstico SMTP con TLS y confirmación de autenticación

## 3. Aísla la configuración temporal y protege las credenciales SMTP

## 4. Añade menú, argumentos, comparación concurrente y estadísticas de conectividad

## 5. Exporta informes privados Markdown y JSON con identificación y tiempos

## 6. Pruebas
13 casos locales aprobados con el binario C++ y servidores efímeros, incluidos TLS, AUTH, sobres SMTP, envío, errores, menú, terminal y exportación.

## 7. Integración
Make compila el ejecutable y el instalador comprueba su versión. El paquete mantiene bin/automonitor-mailcheck. Pruebas del binario optimizado aprobadas.
