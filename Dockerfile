FROM ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get -y upgrade && \
    apt-get install -y --no-install-recommends build-essential clang cmake libpugixml-dev python3 python3-pip && \
    rm -rf /var/lib/apt/lists/*
RUN pip install matplotlib==3.10.9