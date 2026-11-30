# ReliefRoute web app: C++ REST server + browser frontend in one container.
# Build:  docker build -t reliefroute .
# Run:    docker run -p 8080:8080 reliefroute   then open http://localhost:8080/
# Hosting platforms (e.g. Render) set PORT; the server reads it.

# --- build stage: compile and run the unit tests (a failing test stops the build)
FROM ubuntu:24.04 AS build
RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ cmake make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY core core
COPY cli cli
COPY server server
COPY third_party third_party
COPY tests tests
COPY data/sample data/sample
COPY data/case_study data/case_study
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j"$(nproc)" --target reliefroute-server unit-tests \
    && ./build/unit-tests

# --- run stage: only the server, the frontend and the scenario data
FROM ubuntu:24.04
WORKDIR /app
COPY --from=build /src/build/reliefroute-server /app/reliefroute-server
COPY web web
COPY data/sample data/sample
COPY data/case_study data/case_study
ENV PORT=8080
EXPOSE 8080
CMD ["/app/reliefroute-server", "--root", "/app", "--host", "0.0.0.0"]
