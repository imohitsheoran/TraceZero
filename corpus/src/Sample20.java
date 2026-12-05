public class Sample20 {
    private final int value = 20;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample20().add(1));
    }
}
