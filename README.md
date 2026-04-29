# Chat TCP - Cliente/Servidor con SSL

## Descripción
Este proyecto implementa un sistema de chat cliente-servidor utilizando TCP con seguridad SSL/TLS. El servidor puede manejar múltiples clientes simultáneamente y retransmite los mensajes entre todos los clientes conectados.

## Características principales
- Comunicación segura mediante SSL/TLS (TLS 1.2)
- Soporte para múltiples clientes simultáneos
- Interfaz básica de línea de comandos
- Detección y manejo de desconexiones
- Validación de certificados (en el cliente)

## Requisitos
- Boost.Asio (versión 1.66 o superior)
- OpenSSL
- Compilador C++ compatible con C++11

## Instalación y configuración

### Servidor
1. Generar certificado SSL y clave privada:
   ```bash
   openssl req -x509 -newkey rsa:4096 -keyout key.pem -out cert.pem -days 365 -nodes
   ```
2. Asegurarse que los archivos `cert.pem` y `key.pem` estén en el mismo directorio que el servidor

## Compilación
Compilar con un compilador C++ que soporte C++11 y enlazar con las bibliotecas necesarias:

```bash
# Para el servidor
g++ -std=c++11 server.cpp -o server -lboost_system -lssl -lcrypto

# Para el cliente
g++ -std=c++11 cliente.cpp -o cliente -lboost_system -lssl -lcrypto -lpthread
```

## Uso

### Servidor
```bash
./server
```

El servidor escuchará en el puerto 1234 por defecto.

### Cliente
```bash
./cliente
```

El cliente se conectará por defecto a `127.0.0.1:1234`.

## Comandos del cliente
- Escriba mensajes normales para enviarlos al chat
- `exit` - Cierra la conexión
- Mensajes vacíos son ignorados

## Estructura del código
- **cliente.cpp**: Implementa el cliente del chat con:
  - Conexión SSL segura
  - Hilo separado para entrada de usuario
  - Manejo de señales para cierre limpio

- **server.cpp**: Implementa el servidor del chat con:
  - Manejo de múltiples clientes
  - Retransmisión de mensajes
  - Limpieza automática de clientes desconectados

## Notas de seguridad
- El cliente tiene la verificación de certificados desactivada (`ssl::verify_none`)
- Para producción, se recomienda implementar verificación adecuada de certificados
- El servidor usa un certificado autofirmado (generado con OpenSSL)

## Licencia
Este proyecto está bajo la licencia MIT. Ver el archivo LICENSE para más detalles.

## Contribuciones
Las contribuciones son bienvenidas. Por favor, abre un issue o envía un pull request con tus mejoras.
