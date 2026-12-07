FROM gcc:latest
WORKDIR /app
COPY csw_main.c .
RUN gcc -o csw_main csw_main.c
CMD ["./csw_main"]