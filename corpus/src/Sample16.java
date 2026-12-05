public class Sample16 {
    private final int value = 16;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample16().add(1));
    }
}
